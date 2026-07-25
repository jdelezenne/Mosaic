#pragma once

#include "Mosaic/Core/Platform/Platform.hpp"
#include "Mosaic/UI/Common.hpp"

#include "Mosaic/Core/Foundation.hpp"

namespace Mosaic::UI::Platform
{
    bool initialize();
    bool finalize();

#if defined(MOSAIC_PLATFORM_WINDOWS)

    GLuint SystemIconService::createTextureFromHICON(HICON hIcon, int& width, int& height);
    Vector<uint8> extractPixelsFromHICON(HICON hIcon, int& width, int& height);
    bool convertHICONToGLFWImage(HICON hIcon, GLFWimage* outImage);
    void setGLFWIconFromResource(GLFWwindow* window, int iconNameID);
#endif
}
