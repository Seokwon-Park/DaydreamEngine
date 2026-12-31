#pragma once

#include "RenderGraphPass.h"
#include "RenderGraphDrawList.h"

#include "Daydream/Graphics/Pools/TexturePool/Texture2DPool.h"

namespace Daydream
{
	class CommandRecorder;
	class FrameResources;
	class RenderGraphPreview;

	struct RenderGraphResourceDesc
	{
		RenderFormat format;
		UInt32 width;
		UInt32 height;

		// Only this much of the texture is drawn, from its top left. All of it if 0.
		UInt32 drawWidth = 0;
		UInt32 drawHeight = 0;
	};

	struct ResourceNode
	{
		String name;
		RenderFormat format = RenderFormat::UNKNOWN;
		UInt32 width = 0;
		UInt32 height = 0;
		UInt32 drawWidth = 0;
		UInt32 drawHeight = 0;

		// First and last pass that touch it, in execution order.
		UInt32 firstPass = UINT32_MAX;
		UInt32 lastPass = UINT32_MAX;

		// Owned by someone else: never taken from or returned to the pool.
		bool isExternal = false;
		const Texture2DAllocation* external = nullptr;

		// Taken from the pool, only while a pass needs it.
		Texture2DAllocation allocation;

		const Texture2DAllocation& GetAllocation() const { return isExternal ? *external : allocation; }
	};

	class RenderGraph
	{
	public:
		// The device and _frameResources have to outlive this. _quad covers the screen in passes that have nothing to draw.
		RenderGraph(RenderDevice& _device, FrameResources& _frameResources, const Mesh* _quad);
		~RenderGraph();

		RenderGraphResourceHandle AddResource(const String& _name, const RenderGraphResourceDesc& _desc);
		// Only borrows _texture: it has to outlive Execute.
		RenderGraphResourceHandle AddExternalWriteResource(const String& _name, const Texture2DAllocation& _texture, UInt32 _drawWidth = 0, UInt32 _drawHeight = 0);
		RenderGraphPassHandle AddRenderPass(const String& _name, const RenderPassDesc& _desc);

		// Values every pass can use. A shader gets the ones it asks for by name.
		template<typename T>
		void SetConstant(StringID _name, const T& _data) { blackboard.SetConstant(_name, _data); }
		// Shaders read it as StructuredBuffer<T>. They do not know its length, so pass that in a constant.
		template<typename T>
		void SetBuffer(StringID _name, const Array<T>& _elements) { blackboard.SetBuffer(_name, _elements); }
		void SetTexture(StringID _name, const Texture* _texture) { blackboard.SetTexture(_name, _texture); }
		void SetTexture(StringID _name, const TextureView* _srv, const Sampler* _sampler) { blackboard.SetTexture(_name, _srv, _sampler); }

		const Array<ResourceNode>& GetResourceNodes() const { return resources; }
		const Array<RenderGraphPass>& GetRenderPasses() const { return passes; }
		// Indices of the passes in the order they run. Empty if the graph could not be compiled.
		const Array<UInt32>& GetExecutionOrder() const { return executionOrder; }

		// Bound to the shader as _bindName, or as the resource's own name if empty.
		void Read(RenderGraphPassHandle _pass, RenderGraphResourceHandle _resource, StringID _bindName = StringID());
		// Goes to the shader's outputs in call order.
		void Write(RenderGraphPassHandle _pass, RenderGraphResourceHandle _resource, AttachmentLoadOp _loadOp = AttachmentLoadOp::Clear, AttachmentStoreOp _storeOp = AttachmentStoreOp::Store);
		void WriteDepthStencil(RenderGraphPassHandle _pass, RenderGraphResourceHandle _resource, AttachmentLoadOp _loadOp = AttachmentLoadOp::Clear, AttachmentStoreOp _storeOp = AttachmentStoreOp::Store);

		// Returns false and logs why if the graph can't run. Execute then does nothing.
		bool Compile();
		// Stops at a pass whose textures can't be created. What the passes before it drew stays.
		void Execute(CommandRecorder& _recorder);
		void Reset();

		// Execute lets it draw the texture it asks for. It has to outlive this, or be taken away with nullptr.
		void SetPreview(RenderGraphPreview* _preview) { preview = _preview; }

	private:
		bool IsValid(RenderGraphPassHandle _pass, RenderGraphResourceHandle _resource) const;

		void SortPasses();
		void BuildDependencyGraph(Array<Array<UInt32>>& _edges, Array<UInt32>& _inDegree) const;
		// True if _before has to run before _after.
		bool IsDependent(UInt32 _before, UInt32 _after) const;
		void ComputeLifetimes();

		bool ValidatePass(const RenderGraphPass& _pass, const Array<bool>& _written);
		void WarnMissingBindings(const RenderGraphPass& _pass);
		bool CreatePipelineState(RenderGraphPass& _pass) const;

		// Takes the textures the pass is the first to write. Returns false if one could not be created.
		bool AllocateTargets(UInt32 _passId);
		void DrawItems(CommandRecorder& _recorder, const RenderGraphPass& _pass) const;
		void DrawFullScreen(CommandRecorder& _recorder) const;
		void CapturePreview(CommandRecorder& _recorder, const RenderGraphPass& _pass, bool _isBefore) const;

		// The graph is rebuilt every frame, so a message is logged only the first time.
		bool IsFirstReport(const String& _message);

		RenderDevice& device;
		FrameResources& frameResources;

		RenderGraphBlackboard blackboard;
		Array<ResourceNode> resources;
		Array<RenderGraphPass> passes;
		Array<UInt32> executionOrder;
		HashMap<String, bool> reported;

		const Mesh* quadMesh = nullptr;
		RenderGraphPreview* preview = nullptr;
	};
}
