#pragma once

#include "Base/StringID.h"
#include <DaydreamMath/BaseTypes.h>
#include <Daydream/Enum/RendererEnums.h>

namespace Daydream
{
	struct RenderGraphResourceHandle
	{
		UInt32 id = UINT32_MAX;
		bool IsValid() const { return id != UINT32_MAX; }
	};
	struct RenderGraphPassHandle
	{
		UInt32 id = UINT32_MAX;
		bool IsValid() const { return id != UINT32_MAX; };
	};

	struct RenderGraphTextureDesc
	{
		RenderFormat format = RenderFormat::UNKNOWN;
		
	};
	
	struct RenderGraphRead
	{
		UInt32 resource = UINT32_MAX; 
		StringID bindName;
	};
	struct RenderGraphWrite 
	{
		UInt32 resource = UINT32_MAX;
		AttachmentLoadOp loadOp = AttachmentLoadOp::Clear;
		AttachmentStoreOp storeOp = AttachmentStoreOp::Store;
	};
}