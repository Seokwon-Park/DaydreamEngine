require('vstudio')

local vs = premake.vstudio.vc2010

local function vcpkg(prj)
    premake.w('<VcpkgTriplet>x64-windows-static</VcpkgTriplet>')
    premake.w('<VcpkgEnabled>false</VcpkgEnabled>')
    premake.w('<VcpkgManifestInstall>false</VcpkgManifestInstall>')
    premake.w('<VcpkgAutoLink>false</VcpkgAutoLink>')  
end

premake.override(premake.vstudio.vc2010.elements, "globals", function(base, prj)
    local calls = base(prj)
    table.insertafter(calls, vs.globals, vcpkg)
    return calls
end)

-- The Vulkan SDK is needed by every backend, not only Vulkan:
-- SPIRV-Cross (shader reflection) also comes from it.
-- Stop here instead of generating projects with an empty include path,
-- which otherwise shows up later as dozens of missing-header compile errors.
local vulkanSdk = os.getenv("VULKAN_SDK")
if vulkanSdk == nil or vulkanSdk == "" then
	error("VULKAN_SDK is not set. Install the Vulkan SDK and open a new terminal.", 0)
end

workspace "Daydream"
	architecture "x64"
	startproject "Sandbox"
	
	configurations
	{
		"Debug",
		"Release",
	}

	IncludeDir = {}
	IncludeDir["GLFW"] = "Daydream/Vendor/glfw/include"
	IncludeDir["glad"] = "Daydream/Vendor/glad/include"
	IncludeDir["glm"] = "Daydream/Vendor/glm"
	IncludeDir["DaydreamMath"] = "Daydream/Vendor/DaydreamMath"
	IncludeDir["DreamSTL"] = "Daydream/Vendor/DreamSTL/Include"
	IncludeDir["ImGui"] = "Daydream/Vendor/imgui"
	IncludeDir["stb"] = "Daydream/Vendor/stb"
	IncludeDir["dxcompiler"] = "Daydream/Vendor/dxcompiler/include"
	IncludeDir["VulkanMemoryAllocator"] = "Daydream/Vendor/VulkanMemoryAllocator"
	IncludeDir["D3D12MemoryAllocator"] = "Daydream/Vendor/D3D12MemoryAllocator"
	IncludeDir["ImGuizmo"] = "Daydream/Vendor/ImGuizmo"
	IncludeDir["ImGuiNodeEditor"] = "Daydream/Vendor/imgui-node-editor"
	IncludeDir["stduuid"] = "Daydream/Vendor/stduuid/include"
	IncludeDir["yaml"] = "Daydream/Vendor/yaml-cpp/include"
	IncludeDir["nfd"] = "Daydream/Vendor/nfd-extended/src/include"
	IncludeDir["xxHash"] = "Daydream/Vendor/xxHash"
	IncludeDir["ReverieGUI"] = "Daydream/Vendor/ReverieGUI/Include"
	IncludeDir["ReverieOpenGL"] = "Daydream/Vendor/ReverieGUI/Backends/Renderer/OpenGL"
	IncludeDir["ReverieDX11"] = "Daydream/Vendor/ReverieGUI/Backends/Renderer/DX11"
	IncludeDir["ReverieDX12"] = "Daydream/Vendor/ReverieGUI/Backends/Renderer/DX12"
	IncludeDir["ReverieVulkan"] = "Daydream/Vendor/ReverieGUI/Backends/Renderer/Vulkan"
	IncludeDir["ReverieWin32"] = "Daydream/Vendor/ReverieGUI/Backends/Platform/Win32"

	include "Daydream/Vendor/glfw"
	include "Daydream/Vendor/glad"
	include "Daydream/Vendor/imgui"
	include "Daydream/Vendor/yaml-cpp"
	include "Daydream/Vendor/nfd-extended"

	-- ReverieGUI must use the engine's DaydreamMath, not its own submodule.
	RV_DAYDREAMMATH_DIR = path.getabsolute(IncludeDir["DaydreamMath"])
	include "Daydream/Vendor/ReverieGUI"
	include "Daydream/Vendor/ReverieGUI/Backends"
		
project "Daydream"
	location "Daydream"
	kind "StaticLib"
	language "C++"
	cppdialect "C++20"
	staticruntime "off"

	targetdir ("Build/Bin/%{cfg.buildcfg}/%{prj.name}")
	objdir ("Build/Intermediate/%{cfg.buildcfg}/%{prj.name}")

	pchheader "DaydreamPCH.h"
	pchsource "%{prj.name}/Source/DaydreamPCH.cpp"

	files
	{
		"%{prj.name}/Source/**.h",
		"%{prj.name}/Source/**.cpp",
		"%{prj.name}/Vendor/stb/**.h",
		"%{prj.name}/Vendor/stb/**.cpp",
		"%{prj.name}/Vendor/glm/glm/**.hpp",
 		"%{prj.name}/Vendor/glm/glm/**.inl",
 		"%{prj.name}/Vendor/DaydreamMath/DaydreamMath/**.h",
 		"%{prj.name}/Vendor/DreamSTL/Include/**.h",
 		"%{prj.name}/Vendor/DreamSTL/Include/**.inl",
 		"%{prj.name}/Vendor/VulkanMemoryAllocator/**.cpp",
 		"%{prj.name}/Vendor/D3D12MemoryAllocator/**.cpp",
 		"%{prj.name}/Vendor/ImGuizmo/ImGuizmo.h",
 		"%{prj.name}/Vendor/ImGuizmo/ImGuizmo.cpp",
 		"%{prj.name}/Vendor/imgui-node-editor/*.h",
 		"%{prj.name}/Vendor/imgui-node-editor/*.cpp",
 		"%{prj.name}/Vendor/imgui-node-editor/*.inl",
		"%{prj.name}/Vendor/xxHash/*.h",
        "%{prj.name}/Vendor/xxHash/*.c"
	}
	-- Unfinished and unused. Add it back together with compute passes.
	removefiles
	{
		"%{prj.name}/Source/Daydream/Graphics/States/PipelineState/ComputePipelineState.*"
	}
	includedirs
	{
		"%{prj.name}/Source",
		"%{prj.name}/Vendor/spdlog/include",
		"%{IncludeDir.GLFW}",
		"%{IncludeDir.glad}",
		"%{IncludeDir.ImGui}",
		"%{IncludeDir.glm}",
		"%{IncludeDir.DaydreamMath}",
		"%{IncludeDir.DreamSTL}",
		"%{IncludeDir.stb}",
		"%{IncludeDir.dxcompiler}",
		"%{IncludeDir.VulkanMemoryAllocator}",
		"%{IncludeDir.D3D12MemoryAllocator}",
		"%{IncludeDir.ImGuizmo}",
		"%{IncludeDir.ImGuiNodeEditor}",
		"%{IncludeDir.stduuid}",
		"%{IncludeDir.yaml}",
		"%{IncludeDir.nfd}",
		"%{IncludeDir.xxHash}",
		"%{IncludeDir.ReverieGUI}",
		"%{IncludeDir.ReverieOpenGL}",
		"%{IncludeDir.ReverieDX11}",
		"%{IncludeDir.ReverieDX12}",
		"%{IncludeDir.ReverieVulkan}",
		"%{IncludeDir.ReverieWin32}",
		"$(VULKAN_SDK)/Include",
	}
	libdirs 
	{
		"Daydream/Vendor/dxcompiler",
        "$(VULKAN_SDK)/Lib",
    }
	links
	{
		"GLFW",
		"glad",
		"ImGui",
		"yaml-cpp",
		"nfd-extended",
		"ReverieGUI",
		"ReverieGUI.OpenGL",
		"ReverieGUI.DX11",
		"ReverieGUI.DX12",
		"ReverieGUI.Vulkan",
		"ReverieGUI.Win32",
		"vulkan-1.lib",
		"dxcompiler.lib",
		"dxil.lib",
		"opengl32.lib",
	}

	defines
	{
		"YAML_CPP_STATIC_DEFINE",
		"GLM_FORCE_LEFT_HANDED",
		"GLM_FORCE_DEPTH_ZERO_TO_ONE"
	}

	filter "files:Daydream/Vendor/ImGuizmo/**.cpp"
		enablepch "Off"

	filter "files:Daydream/Vendor/imgui-node-editor/*.cpp"
		enablepch "Off"

	filter "files:Daydream/Vendor/xxHash/*.c"
		enablepch "Off"

	filter "system:windows"
		cppdialect "C++20"
		systemversion "latest"
		defines
		{
			"DAYDREAM_PLATFORM_WINDOWS",
			"GLFW_INCLUDE_NONE"
		}
		buildoptions { "/utf-8" }
		multiprocessorcompile "On"


	filter "configurations:Debug"
		defines "DAYDREAM_DEBUG"
		symbols "On"
		runtime "Debug"
		links 
		{
			"spirv-cross-cd.lib",
			"spirv-cross-cored.lib",
			"spirv-cross-cppd.lib",
			"spirv-cross-glsld.lib",
			"spirv-cross-hlsld.lib",
			"spirv-cross-msld.lib",
			"spirv-cross-reflectd.lib",
			"spirv-cross-utild.lib",
        }
	filter "configurations:Release"
		defines "DAYDREAM_RELEASE"
		symbols "On"
		runtime "Release"
		links 
		{
			"spirv-cross-c.lib",
			"spirv-cross-core.lib",
			"spirv-cross-cpp.lib",
			"spirv-cross-glsl.lib",
			"spirv-cross-hlsl.lib",
			"spirv-cross-msl.lib",
			"spirv-cross-reflect.lib",
			"spirv-cross-util.lib",
        }
	
project "Sandbox"
	location "Sandbox"
	kind "ConsoleApp"
	language "C++"
	cppdialect "C++20"
	staticruntime "off"

	targetdir ("Build/Bin/%{cfg.buildcfg}/%{prj.name}")
	objdir ("Build/Intermediate/%{cfg.buildcfg}/%{prj.name}")
	postbuildcommands { "{COPYFILE} %[Daydream/Vendor/dxcompiler/dxcompiler.dll] %[Build/Bin/%{cfg.buildcfg}/%{prj.name}]" }
	postbuildcommands { "{COPYFILE} %[Daydream/Vendor/dxcompiler/dxil.dll] %[Build/Bin/%{cfg.buildcfg}/%{prj.name}]" }
	files
	{
		"%{prj.name}/Source/**.h",
		"%{prj.name}/Source/**.cpp"
	}
	includedirs
	{
		"Daydream/Vendor/spdlog/include",
		"Daydream/Source",
		"Daydream/Vendor",
		"%{IncludeDir.DaydreamMath}",
		"%{IncludeDir.DreamSTL}",
		"%{IncludeDir.ImGui}",
		"%{IncludeDir.ImGuizmo}",
		"%{IncludeDir.ImGuiNodeEditor}",
		"%{IncludeDir.stduuid}",
	}
	links
	{
		"Daydream",
	}
	filter "system:windows"
		cppdialect "C++20"
		systemversion "latest"
		defines
		{
			"DAYDREAM_PLATFORM_WINDOWS",
		}
		buildoptions { "/utf-8" }
		multiprocessorcompile "On"
	filter "configurations:Debug"
		defines "DAYDREAM_DEBUG"
		symbols "On"
		runtime "Debug"
	filter "configurations:Release"
		defines "DAYDREAM_RELEASE"
		symbols "On"
		runtime "Release"

project "DaydreamEditor"
	location "DaydreamEditor"
	kind "ConsoleApp"
	language "C++"
	cppdialect "C++20"
	staticruntime "off"

	targetdir ("Build/Bin/%{cfg.buildcfg}/%{prj.name}")
	objdir ("Build/Intermediate/%{cfg.buildcfg}/%{prj.name}")
	postbuildcommands { "{COPYFILE} %[Daydream/Vendor/dxcompiler/dxcompiler.dll] %[Build/Bin/%{cfg.buildcfg}/%{prj.name}]" }
	postbuildcommands { "{COPYFILE} %[Daydream/Vendor/dxcompiler/dxil.dll] %[Build/Bin/%{cfg.buildcfg}/%{prj.name}]" }

	files
	{
		"%{prj.name}/Source/**.h",
		"%{prj.name}/Source/**.cpp"
	}
	-- The node editor needs functions that our ImGui no longer has.
	-- It will be rewritten with ReverieGUI.
	removefiles
	{
		"%{prj.name}/Source/EditorPanels/UI/Node/**",
		"%{prj.name}/Source/EditorPanels/RenderGraphPanel.*"
	}
	includedirs
	{
		"Daydream/Vendor/spdlog/include",
		"Daydream/Source",
		"Daydream/Vendor",
		"%{IncludeDir.DaydreamMath}",
		"%{IncludeDir.DreamSTL}",
		"%{IncludeDir.ImGui}",
		"%{IncludeDir.ImGuizmo}",
		"%{IncludeDir.ImGuiNodeEditor}",
		"%{IncludeDir.ReverieGUI}",
		"%{IncludeDir.stduuid}",
	}
	links
	{
		"Daydream",
	}
	filter "system:windows"
		cppdialect "C++20"
		systemversion "latest"
		defines
		{
			"DAYDREAM_PLATFORM_WINDOWS",
		}
		buildoptions { "/utf-8" }
		multiprocessorcompile "On"
	filter "configurations:Debug"
		defines "DAYDREAM_DEBUG"
		symbols "On"
		runtime "Debug"
	filter "configurations:Release"
		defines "DAYDREAM_RELEASE"
		symbols "On"
		runtime "Release"
