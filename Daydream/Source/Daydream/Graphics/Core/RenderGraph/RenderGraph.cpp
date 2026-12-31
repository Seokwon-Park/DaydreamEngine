#include "DaydreamPCH.h"
#include "RenderGraph.h"
#include "RenderGraphPreview.h"

#include "Daydream/Graphics/Core/CommandRecorder.h"
#include "Daydream/Graphics/Core/FrameResources.h"
#include "Daydream/Graphics/Core/RenderDevice.h"
#include "Daydream/Graphics/Resources/Material.h"
#include "Daydream/Graphics/Resources/Mesh.h"
#include "Daydream/Graphics/Resources/Struct/TransformData.h"
#include "Daydream/Graphics/Utility/GraphicsUtility.h"

namespace Daydream
{
	namespace
	{
		bool ReadsResource(const RenderGraphPass& _pass, UInt32 _resource)
		{
			for (const RenderGraphRead& read : _pass.GetReads())
			{
				if (read.resource == _resource) return true;
			}
			return false;
		}

		const RenderGraphWrite* FindWrite(const RenderGraphPass& _pass, UInt32 _resource)
		{
			for (const RenderGraphWrite& write : _pass.GetColorWrites())
			{
				if (write.resource == _resource) return &write;
			}
			return _pass.GetDepthWrite().resource == _resource ? &_pass.GetDepthWrite() : nullptr;
		}

		// Calls _func with every connected color and depth write.
		template<typename Func>
		void ForEachWrite(const RenderGraphPass& _pass, Func&& _func)
		{
			for (const RenderGraphWrite& write : _pass.GetColorWrites())
			{
				if (write.resource != UINT32_MAX) _func(write);
			}
			if (_pass.GetDepthWrite().resource != UINT32_MAX) _func(_pass.GetDepthWrite());
		}
	}

	RenderGraph::RenderGraph(RenderDevice& _device, FrameResources& _frameResources, const Mesh* _quad)
		: device(_device), frameResources(_frameResources), quadMesh(_quad)
	{
	}

	RenderGraph::~RenderGraph()
	{

	}

	RenderGraphResourceHandle RenderGraph::AddResource(const String& _name, const RenderGraphResourceDesc& _desc)
	{
		ResourceNode node{};
		node.name = _name;
		node.format = _desc.format;
		node.width = _desc.width;
		node.height = _desc.height;
		node.drawWidth = _desc.drawWidth != 0 ? _desc.drawWidth : node.width;
		node.drawHeight = _desc.drawHeight != 0 ? _desc.drawHeight : node.height;

		resources.Add(Move(node));
		return { static_cast<UInt32>(resources.Size() - 1) };
	}

	RenderGraphResourceHandle RenderGraph::AddExternalWriteResource(const String& _name, const Texture2DAllocation& _textureAlloc, UInt32 _drawWidth, UInt32 _drawHeight)
	{
		ResourceNode node{};
		node.name = _name;
		node.format = _textureAlloc.texture->GetFormat();
		node.width = _textureAlloc.texture->GetWidth();
		node.height = _textureAlloc.texture->GetHeight();
		node.drawWidth = _drawWidth != 0 ? _drawWidth : node.width;
		node.drawHeight = _drawHeight != 0 ? _drawHeight : node.height;
		node.isExternal = true;
		node.external = &_textureAlloc;

		resources.Add(Move(node));
		return { static_cast<UInt32>(resources.Size() - 1) };
	}

	RenderGraphPassHandle RenderGraph::AddRenderPass(const String& _name, const RenderPassDesc& _desc)
	{
		passes.Emplace(_name, _desc);
		return { static_cast<UInt32>(passes.Size() - 1) };
	}

	void RenderGraph::Read(RenderGraphPassHandle _pass, RenderGraphResourceHandle _resource, StringID _bindName)
	{
		if (!IsValid(_pass, _resource)) return;
		passes[_pass.id].AddRead({ _resource.id, _bindName.IsEmpty() ? StringID(resources[_resource.id].name) : _bindName });
	}

	void RenderGraph::Write(RenderGraphPassHandle _pass, RenderGraphResourceHandle _resource, AttachmentLoadOp _loadOp, AttachmentStoreOp _storeOp)
	{
		if (!IsValid(_pass, _resource)) return;
		passes[_pass.id].AddColorWrite({ _resource.id, _loadOp, _storeOp });
	}

	void RenderGraph::WriteDepthStencil(RenderGraphPassHandle _pass, RenderGraphResourceHandle _resource, AttachmentLoadOp _loadOp, AttachmentStoreOp _storeOp)
	{
		if (!IsValid(_pass, _resource)) return;
		if (!GraphicsUtility::IsDepthFormat(resources[_resource.id].format))
		{
			DAYDREAM_CORE_ERROR("Write Depth Resource must be depth format");
			return;
		}
		passes[_pass.id].SetDepthWrite({ _resource.id, _loadOp, _storeOp });
	}

	bool RenderGraph::Compile()
	{
		SortPasses();

		bool isValid = executionOrder.Size() == passes.Size();
		if (!isValid && IsFirstReport("cycle"))
		{
			DAYDREAM_CORE_ERROR("[RenderGraph] Passes depend on each other in a cycle");
		}

		Array<bool> written(resources.Size(), false);
		for (UInt32 passId : executionOrder)
		{
			// Checks every pass, so all problems are logged at once.
			isValid &= ValidatePass(passes[passId], written);
			ForEachWrite(passes[passId], [&](const RenderGraphWrite& _write) { written[_write.resource] = true; });
		}

		if (!isValid)
		{
			executionOrder.Clear();
			return false;
		}

		ComputeLifetimes();
		for (RenderGraphPass& pass : passes)
		{
			WarnMissingBindings(pass);
			isValid &= CreatePipelineState(pass);
		}
		if (!isValid) executionOrder.Clear();
		return isValid;
	}

	void RenderGraph::Execute(CommandRecorder& _recorder)
	{
		if (preview != nullptr) preview->BeginFrame();

		for (UInt32 passId : executionOrder)
		{
			const RenderGraphPass& pass = passes[passId];
			CapturePreview(_recorder, pass, true);

			if (!AllocateTargets(passId))
			{
				// The passes after this one read what it draws, so none of them can run.
				for (ResourceNode& resource : resources)
				{
					if (!resource.isExternal) frameResources.GetTextures().ReturnAllocation(resource.allocation);
				}
				return;
			}

			RenderingInfo renderingInfo{};

			auto prepareTarget = [&](const RenderGraphWrite& _write) -> const Texture2DAllocation&
				{
					const ResourceNode& resource = resources[_write.resource];
					renderingInfo.renderArea.width = resource.drawWidth;
					renderingInfo.renderArea.height = resource.drawHeight;
					return resource.GetAllocation();
				};

			for (const RenderGraphWrite& write : pass.GetColorWrites())
			{
				const Texture2DAllocation& target = prepareTarget(write);

				AttachmentDesc attachDesc{};
				attachDesc.view = target.renderTargetView.Get();
				attachDesc.loadOp = write.loadOp;
				attachDesc.storeOp = write.storeOp;
				renderingInfo.colorAttachments.Add(attachDesc);

				_recorder.TransitionTextureState(target.texture.Get(), ResourceState::RenderTarget);
			}

			const RenderGraphWrite& depthWrite = pass.GetDepthWrite();
			if (depthWrite.resource != UINT32_MAX)
			{
				const Texture2DAllocation& target = prepareTarget(depthWrite);

				AttachmentDesc attachDesc{};
				attachDesc.view = target.depthStencilView.Get();
				attachDesc.loadOp = depthWrite.loadOp;
				attachDesc.storeOp = depthWrite.storeOp;
				renderingInfo.depthAttachment = attachDesc;

				_recorder.TransitionTextureState(target.texture.Get(), ResourceState::DepthWrite);
			}

			for (const RenderGraphRead& read : pass.GetReads())
			{
				_recorder.TransitionTextureState(resources[read.resource].GetAllocation().texture.Get(), ResourceState::ShaderResource);
			}

			renderingInfo.renderArea.x = 0;
			renderingInfo.renderArea.y = 0;

			_recorder.BeginRendering(renderingInfo);
			_recorder.BindPipelineState(pass.GetPipelineState());

			for (const RenderGraphRead& read : pass.GetReads())
			{
				_recorder.BindShaderResourceView(read.bindName, resources[read.resource].GetAllocation().texture.Get());
			}
			// Without its values the pass only clears its targets.
			if (blackboard.BindFor(_recorder, frameResources, pass.GetPipeline(), &pass.GetDesc().overrides))
			{
				// A shader that uses "World" draws meshes even when there are none this frame.
				if (pass.GetPipeline()->GetPipelineType() == PipelineType::Geometry || !pass.GetDesc().drawList.IsEmpty())
				{
					DrawItems(_recorder, pass);
				}
				else
				{
					DrawFullScreen(_recorder);
				}
			}

			_recorder.EndRendering(renderingInfo);
			CapturePreview(_recorder, pass, false);

			// Give back the textures no later pass needs.
			for (ResourceNode& resource : resources)
			{
				if (!resource.isExternal && resource.lastPass == passId)
				{
					frameResources.GetTextures().ReturnAllocation(resource.allocation);
				}
			}
		}
	}

	void RenderGraph::Reset()
	{
		resources.Clear();
		passes.Clear();
		executionOrder.Clear();
		blackboard.Clear();
	}

	bool RenderGraph::IsValid(RenderGraphPassHandle _pass, RenderGraphResourceHandle _resource) const
	{
		// An invalid handle's id is UINT32_MAX, so it is out of range too.
		if (_pass.id < passes.Size() && _resource.id < resources.Size()) return true;

		DAYDREAM_CORE_ERROR("[RenderGraph] Invalid handle (pass {}, resource {})", _pass.id, _resource.id);
		return false;
	}

	void RenderGraph::SortPasses()
	{
		executionOrder.Clear();

		Array<Array<UInt32>> edges;
		Array<UInt32> inDegree;
		BuildDependencyGraph(edges, inDegree);

		//렌더링 순서 위상정렬
		Queue<UInt32> readyPasses;
		for (UInt32 i = 0; i < inDegree.Size(); i++)
		{
			//선행 작업이 없으면 추가
			if (inDegree[i] == 0)
			{
				readyPasses.Enqueue(i);
			}
		}

		while (!readyPasses.IsEmpty())
		{
			UInt32 passId = readyPasses.Dequeue();
			executionOrder.Add(passId);

			for (UInt32 next : edges[passId])
			{
				if (--inDegree[next] == 0)
				{
					readyPasses.Enqueue(next);
				}
			}
		}
	}

	void RenderGraph::BuildDependencyGraph(Array<Array<UInt32>>& _edges, Array<UInt32>& _inDegree) const
	{
		_edges = Array<Array<UInt32>>(passes.Size());
		_inDegree = Array<UInt32>(passes.Size());

		for (UInt32 before = 0; before < passes.Size(); before++)
		{
			for (UInt32 after = 0; after < passes.Size(); after++)
			{
				if (before != after && IsDependent(before, after))
				{
					_edges[before].Add(after);
					_inDegree[after]++;
				}
			}
		}
	}

	bool RenderGraph::IsDependent(UInt32 _before, UInt32 _after) const
	{
		bool dependent = false;

		ForEachWrite(passes[_before], [&](const RenderGraphWrite& _write)
			{
				const RenderGraphWrite* otherWrite = FindWrite(passes[_after], _write.resource);
				if (otherWrite == nullptr)
				{
					// Reads run after every write.
					dependent |= ReadsResource(passes[_after], _write.resource);
					return;
				}

				// Both write it. Load keeps what is already there, so it runs after the others.
				// Otherwise the pass added first runs first.
				const bool isLoad = _write.loadOp == AttachmentLoadOp::Load;
				const bool isOtherLoad = otherWrite->loadOp == AttachmentLoadOp::Load;
				dependent |= isLoad == isOtherLoad ? _before < _after : isOtherLoad;
			});

		return dependent;
	}

	void RenderGraph::ComputeLifetimes()
	{
		for (UInt32 passId : executionOrder)
		{
			auto touch = [&](UInt32 _resource)
				{
					ResourceNode& resource = resources[_resource];
					if (resource.firstPass == UINT32_MAX) resource.firstPass = passId;
					resource.lastPass = passId;
				};

			for (const RenderGraphRead& read : passes[passId].GetReads()) touch(read.resource);
			ForEachWrite(passes[passId], [&](const RenderGraphWrite& _write) { touch(_write.resource); });
		}
	}

	bool RenderGraph::ValidatePass(const RenderGraphPass& _pass, const Array<bool>& _written)
	{
		bool isValid = true;
		auto fail = [&](const String& _message)
			{
				isValid = false;
				const String message = "Pass " + _pass.GetName() + " " + _message;
				if (IsFirstReport(message)) DAYDREAM_CORE_ERROR("[RenderGraph] {}", message);
			};

		for (UInt32 slot = 0; slot < _pass.GetColorWrites().Size(); slot++)
		{
			if (_pass.GetColorWrites()[slot].resource == UINT32_MAX)
			{
				fail("has nothing connected to shader output " + ToString(slot));
			}
		}

		for (const RenderGraphRead& read : _pass.GetReads())
		{
			const ResourceNode& resource = resources[read.resource];
			if (FindWrite(_pass, read.resource)) fail("reads and writes " + resource.name);
			else if (!resource.isExternal && !_written[read.resource]) fail("reads " + resource.name + ", but no pass writes it");
		}

		const ResourceNode* firstTarget = nullptr;
		ForEachWrite(_pass, [&](const RenderGraphWrite& _write)
			{
				const ResourceNode& resource = resources[_write.resource];
				if (_write.loadOp == AttachmentLoadOp::Load && !resource.isExternal && !_written[_write.resource])
				{
					fail("loads " + resource.name + ", but no pass writes it before");
				}

				if (firstTarget == nullptr) firstTarget = &resource;
				if (resource.width != firstTarget->width || resource.height != firstTarget->height
					|| resource.drawWidth != firstTarget->drawWidth || resource.drawHeight != firstTarget->drawHeight)
				{
					fail("writes " + firstTarget->name + " and " + resource.name + ", which have different sizes");
				}
				if (resource.drawWidth > resource.width || resource.drawHeight > resource.height)
				{
					fail("draws outside of " + resource.name);
				}
			});
		if (firstTarget == nullptr) fail("writes nothing");
		else if (firstTarget->width == 0 || firstTarget->height == 0) fail("writes " + firstTarget->name + ", which has no size");

		return isValid;
	}

	void RenderGraph::WarnMissingBindings(const RenderGraphPass& _pass)
	{
		const RenderGraphBlackboard& overrides = _pass.GetDesc().overrides;
		const auto& materialMap = _pass.GetPipeline()->GetMaterialMap();
		static const StringID world = "World";

		for (const auto& [name, binding] : _pass.GetPipeline()->GetShaderBindingMap())
		{
			// Samplers come with their texture, "World" and material textures with each mesh.
			if (binding.shaderResourceType == ShaderReflectionDataType::Sampler) continue;
			if (name == world || materialMap.Contains(name)) continue;

			bool isFound = false;
			if (binding.shaderResourceType == ShaderReflectionDataType::ConstantBuffer)
			{
				isFound = overrides.HasConstant(name) || blackboard.HasConstant(name);
			}
			else if (binding.shaderResourceType == ShaderReflectionDataType::StructuredBuffer)
			{
				isFound = overrides.HasBuffer(name) || blackboard.HasBuffer(name);
			}
			else
			{
				isFound = overrides.HasTexture(name) || blackboard.HasTexture(name);
				for (const RenderGraphRead& read : _pass.GetReads()) isFound |= read.bindName == name;
			}

			if (!isFound && IsFirstReport("Pass " + _pass.GetName() + " misses " + name.ToString()))
			{
				DAYDREAM_CORE_WARN("[RenderGraph] Pass {}: nothing is set for {}, which its shader uses", _pass.GetName(), name.ToString());
			}
		}
	}

	bool RenderGraph::CreatePipelineState(RenderGraphPass& _pass) const
	{
		GraphicsPipelineStateDesc psoDesc = _pass.GetDesc().psoDesc;

		psoDesc.renderTargetFormats.Clear();
		for (const RenderGraphWrite& write : _pass.GetColorWrites())
		{
			psoDesc.renderTargetFormats.Add(resources[write.resource].format);
		}

		const UInt32 depthResource = _pass.GetDepthWrite().resource;
		psoDesc.depthStencilFormat = depthResource != UINT32_MAX ? resources[depthResource].format : RenderFormat::UNKNOWN;

		const GraphicsPipelineState* pipelineState = device.RequestPipelineState(psoDesc);
		_pass.SetPipelineState(pipelineState);
		return pipelineState != nullptr;
	}

	bool RenderGraph::AllocateTargets(UInt32 _passId)
	{
		bool isAllocated = true;
		ForEachWrite(passes[_passId], [&](const RenderGraphWrite& _write)
			{
				ResourceNode& resource = resources[_write.resource];
				if (resource.isExternal || resource.firstPass != _passId) return;

				resource.allocation = frameResources.GetTextures().AllocateTexture2DHandle(resource.width, resource.height, resource.format);
				isAllocated &= resource.allocation.texture != nullptr;
			});
		return isAllocated;
	}

	void RenderGraph::DrawItems(CommandRecorder& _recorder, const RenderGraphPass& _pass) const
	{
		const ShaderPipeline* pipeline = _pass.GetPipeline();
		const bool usesWorld = pipeline->GetPipelineType() == PipelineType::Geometry;
		const bool usesMaterial = !pipeline->GetMaterialMap().IsEmpty();

		static const StringID world = "World"; // 물체마다 쓰므로 한 번만 만든다
		for (const RenderItem& renderItem : _pass.GetDesc().drawList)
		{
			if (usesWorld)
			{
				TransformConstantBufferData transformData;
				transformData.world = renderItem.worldMatrix.Transposed();
				transformData.worldInverseTranspose = transformData.world.Inversed().Transposed();

				const UInt32 size = sizeof(TransformConstantBufferData);
				UniquePtr<ConstantBuffer> constantBuffer = frameResources.GetConstantBuffers().RequestBuffer(size);
				if (constantBuffer == nullptr) continue;
				_recorder.UpdateConstantBuffer(constantBuffer.Get(), transformData);
				_recorder.BindConstantBuffer(world, constantBuffer.Get());
				frameResources.GetConstantBuffers().ReturnResource(size, Move(constantBuffer));
			}

			_recorder.BindMesh(renderItem.mesh);
			if (usesMaterial && renderItem.material)
			{
				_recorder.BindMaterial(renderItem.material);
			}
			_recorder.DrawIndexed(renderItem.mesh->GetIndexCount());
		}
	}

	void RenderGraph::DrawFullScreen(CommandRecorder& _recorder) const
	{
		_recorder.BindMesh(quadMesh);
		_recorder.DrawIndexed(quadMesh->GetIndexCount());
	}

	void RenderGraph::CapturePreview(CommandRecorder& _recorder, const RenderGraphPass& _pass, bool _isBefore) const
	{
		if (preview == nullptr) return;

		const auto capture = [&](UInt32 _resource)
			{
				if (!preview->IsCaptured() && preview->IsRequested(_pass.GetName(), resources[_resource].name, _isBefore))
				{
					preview->Capture(_recorder, resources[_resource]);
				}
			};
		for (const RenderGraphRead& read : _pass.GetReads()) capture(read.resource);
		ForEachWrite(_pass, [&](const RenderGraphWrite& _write) { capture(_write.resource); });
	}

	bool RenderGraph::IsFirstReport(const String& _message)
	{
		return reported.Add(_message, true).isAdded;
	}
}
