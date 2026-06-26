#pragma once

#include "Mosaic/Builtins/Data/Image.hpp"
#include "Mosaic/UI/Common.hpp"

namespace Mosaic::Graphics
{
    Vector<uint8> convertImageToRGBA(Data::ImageBuffer const& src);

    /// @brief OpenGL shader compilation utilities
    namespace ShaderUtilities
    {
        /// @brief Compile a shader from source code
        /// @param type GL_VERTEX_SHADER, GL_FRAGMENT_SHADER, etc.
        /// @param source Shader source code
        /// @return Compiled shader ID, or 0 if compilation failed
        GLuint compileShader(GLenum type, StringView source);

        /// @brief Create a shader program from vertex and fragment shaders
        /// @param vertexSource Vertex shader source code
        /// @param fragmentSource Fragment shader source code
        /// @return Linked program ID, or 0 if creation/linking failed
        GLuint createProgram(StringView vertexSource, StringView fragmentSource);
    }

    namespace DrawUtilities
    {
        void drawCheckeredBackground(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size, int cellSize, ImU32 colorA, ImU32 colorB);
        void drawSlashedBackground(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& bottomRight, ImU32 backColor, ImU32 slashColor, float thickness, bool forward);
    }
}
