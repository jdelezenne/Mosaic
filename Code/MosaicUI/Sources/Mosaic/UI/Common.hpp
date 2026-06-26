#pragma once

#include "Mosaic/Core/Common.hpp"

// OpenGL
#if defined(MOSAIC_PLATFORM_WINDOWS)

#include <GL/gl.h>
#include <GL/glext.h>

#elif defined(MOSAIC_PLATFORM_MACOS)

#include <OpenGL/gl3.h>

#else
#include <GL/gl.h>
#include <GL/glext.h>
#endif

// GLFW
#include <GLFW/glfw3.h>

#ifdef __APPLE__
#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3native.h>
#endif

// Dear ImGui
#include <imgui.h>
#include <imgui_freetype.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>

namespace Mosaic::UI
{
// Platform-specific modifier keys
#ifdef __APPLE__
    constexpr int PrimaryMod = GLFW_MOD_SUPER;  // For GLFW
    constexpr int PrimaryModifier = Mod::Super; // For internal use
#else
    constexpr int PrimaryMod = GLFW_MOD_CONTROL;  // For GLFW
    constexpr int PrimaryModifier = Mod::Control; // For internal use
#endif
}

#include "Mosaic/UI/ImGui.hpp"
