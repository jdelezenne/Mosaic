#include "Mosaic/Graphics/GraphicsUtilities.hpp"
#include "Mosaic/Core/Logging.hpp"

namespace Mosaic::Graphics::ShaderUtilities
{
    GLuint compileShader(GLenum type, StringView source)
    {
        GLchar const* sourcePtr = static_cast<GLchar const*>(source.asPointer());

        GLuint shader = glCreateShader(type);
        glShaderSource(shader, 1, &sourcePtr, nullptr);
        glCompileShader(shader);

        GLint success = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (!success)
        {
            GLint logLen = 0;
            glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLen);
            std::vector<GLchar> logBuf(static_cast<size_t>(std::max(0, logLen)) + 1);
            if (logLen > 0)
            {
                GLsizei written = 0;
                glGetShaderInfoLog(shader, logLen, &written, logBuf.data());
            }
            char const* typeStr = (type == GL_VERTEX_SHADER) ? "VERTEX" : ((type == GL_FRAGMENT_SHADER) ? "FRAGMENT" : "UNKNOWN");
            MOSAIC_LOG_ERROR("ShaderUtilities", "Shader compile failed [{}]: {}", typeStr, logBuf.data());
            glDeleteShader(shader);
            return 0;
        }

        return shader;
    }

    GLuint createProgram(StringView vertexSource, StringView fragmentSource)
    {
        GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertexSource.asPointer());
        GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSource.asPointer());

        if (!vertexShader || !fragmentShader)
        {
            if (vertexShader)
            {
                glDeleteShader(vertexShader);
            }

            if (fragmentShader)
            {
                glDeleteShader(fragmentShader);
            }

            return 0;
        }

        GLuint program = glCreateProgram();
        glAttachShader(program, vertexShader);
        glAttachShader(program, fragmentShader);
        glLinkProgram(program);

        GLint success = 0;
        glGetProgramiv(program, GL_LINK_STATUS, &success);
        if (!success)
        {
            GLint logLen = 0;
            glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLen);
            std::vector<GLchar> logBuf(static_cast<size_t>(std::max(0, logLen)) + 1);
            if (logLen > 0)
            {
                GLsizei written = 0;
                glGetProgramInfoLog(program, logLen, &written, logBuf.data());
            }
            MOSAIC_LOG_ERROR("ShaderUtilities", "Program link failed: {}", logBuf.data());
            glDeleteProgram(program);
            program = 0;
        }

        glDeleteShader(vertexShader);
        glDeleteShader(fragmentShader);

        return program;
    }
}

namespace Mosaic::Graphics::DrawUtilities
{
    void drawCheckeredBackground(ImDrawList* dl, ImVec2 const& origin, ImVec2 const& size, int cellSize, ImU32 colorA, ImU32 colorB)
    {
        if (!dl)
            return;
        int const w = (int)size.x;
        int const h = (int)size.y;
        for (int y = 0; y < h; y += cellSize)
        {
            for (int x = 0; x < w; x += cellSize)
            {
                bool dark = ((x / cellSize) + (y / cellSize)) % 2 == 0;
                ImU32 col = dark ? colorA : colorB;
                dl->AddRectFilled(ImVec2(origin.x + x, origin.y + y), ImVec2(origin.x + std::min<float>(size.x, x + cellSize), origin.y + std::min<float>(size.y, y + cellSize)), col);
            }
        }
    }

    void drawSlashedBackground(ImDrawList* dl, ImVec2 const& min, ImVec2 const& max, ImU32 backColor, ImU32 slashColor, float thickness, bool forward)
    {
        if (!dl)
            return;
        dl->AddRectFilled(min, max, backColor);
        float width = max.x - min.x;
        float height = max.y - min.y;
        float diag = std::sqrt(width * width + height * height);
        float lineThick = std::max(1.0f, thickness);
        float spacing = lineThick * 2.0f * 1.41421356f;
        for (float o = -diag; o < diag * 2.0f; o += spacing)
        {
            ImVec2 a;
            ImVec2 b;
            if (forward)
            {
                a = ImVec2(min.x + o - diag, max.y + diag);
                b = ImVec2(min.x + o + height + diag, min.y - diag);
            }
            else
            {
                a = ImVec2(min.x + o - diag, min.y - diag);
                b = ImVec2(min.x + o + height + diag, max.y + diag);
            }
            dl->AddLine(a, b, slashColor, lineThick);
        }
    }
}
