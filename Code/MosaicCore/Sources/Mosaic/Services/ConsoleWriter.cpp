#include "Mosaic/Services/ConsoleWriter.hpp"

namespace Mosaic::Console
{
    namespace
    {
        thread_local ConsoleWriter* tlsWriter = nullptr;
    }

    ConsoleWriter* getCurrentWriter()
    {
        return tlsWriter;
    }

    void setCurrentWriter(ConsoleWriter* writer)
    {
        tlsWriter = writer;
    }
}


