#pragma once

#include "Mosaic/Core/Foundation.hpp"
#include "Mosaic/Core/StringBuilder.hpp"
#include <format>

namespace Mosaic::Console
{
    class ConsoleWriter final
    {
    private:
        StringBuilder buffer;
        int indentLevel = 0;
        String indentUnit = "  ";
        bool atLineStart = true;

        void writeIndentIfNeeded()
        {
            if (atLineStart && indentLevel > 0)
            {
                for (int i = 0; i < indentLevel; ++i)
                {
                    buffer.append(indentUnit);
                }
                atLineStart = false;
            }
        }

    public:
        void setIndentUnit(String const& unit)
        {
            indentUnit = unit;
        }

        void indent()
        {
            indentLevel++;
        }

        void outdent()
        {
            if (indentLevel > 0)
            {
                indentLevel--;
            }
        }

        void write(String const& text)
        {
            for (char c : text)
            {
                writeIndentIfNeeded();

                buffer.append(String(1, c));

                if (c == '\n')
                {
                    atLineStart = true;
                }
            }
        }

        template <typename... Args>
        void write(std::format_string<Args...> const fmt, Args&&... args)
        {
            String formattedMessage = std::format(fmt, std::forward<Args>(args)...);
            write(formattedMessage);
        }

        void writeLine()
        {
            writeIndentIfNeeded();

            buffer.appendLine();
            atLineStart = true;
        }

        void writeLine(String const& text)
        {
            write(text);
            if (text.isEmpty() || text.back() != '\n')
            {
                buffer.appendLine();
            }
            atLineStart = true;
        }

        template <typename... Args>
        void writeLine(std::format_string<Args...> const fmt, Args&&... args)
        {
            String formattedMessage = std::format(fmt, std::forward<Args>(args)...);
            writeLine(formattedMessage);
        }

        bool isEmpty() const
        {
            return buffer.getCount() == 0;
        }

        String takeString()
        {
            return buffer.takeString();
        }
    };

    class IndentScope final
    {
    private:
        ConsoleWriter* writer;

    public:
        explicit IndentScope(ConsoleWriter* writer = nullptr);

        ~IndentScope()
        {
            if (writer != nullptr)
            {
                writer->outdent();
            }
        }
    };

    // Context management
    ConsoleWriter* getCurrentWriter();
    void setCurrentWriter(ConsoleWriter* writer);

    // Convenience helpers (no-ops if no current writer)
    inline void write(String const& text)
    {
        if (auto w = getCurrentWriter(); w != nullptr)
        {
            w->write(text);
        }
    }

    template <typename... Args>
    inline void write(std::format_string<Args...> const fmt, Args&&... args)
    {
        if (auto w = getCurrentWriter(); w != nullptr)
        {
            w->write(fmt, std::forward<Args>(args)...);
        }
    }

    inline void writeLine()
    {
        if (auto w = getCurrentWriter(); w != nullptr)
        {
            w->writeLine();
        }
    }

    inline void writeLine(String const& text)
    {
        if (auto w = getCurrentWriter(); w != nullptr)
        {
            w->writeLine(text);
        }
    }

    template <typename... Args>
    inline void writeLine(std::format_string<Args...> const fmt, Args&&... args)
    {
        if (auto w = getCurrentWriter(); w != nullptr)
        {
            w->writeLine(fmt, std::forward<Args>(args)...);
        }
    }

    inline void indent()
    {
        if (auto w = getCurrentWriter(); w != nullptr)
        {
            w->indent();
        }
    }

    inline void outdent()
    {
        if (auto w = getCurrentWriter(); w != nullptr)
        {
            w->outdent();
        }
    }

    class ConsoleContext final
    {
    private:
        ConsoleWriter* previous;

    public:
        explicit ConsoleContext(ConsoleWriter* current)
            : previous(getCurrentWriter())
        {
            setCurrentWriter(current);
        }

        ~ConsoleContext()
        {
            setCurrentWriter(previous);
        }
    };

    inline IndentScope::IndentScope(ConsoleWriter* w)
        : writer(w != nullptr ? w : getCurrentWriter())
    {
        if (this->writer != nullptr)
        {
            this->writer->indent();
        }
    }
}
