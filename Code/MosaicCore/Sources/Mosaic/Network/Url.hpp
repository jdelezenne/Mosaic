#pragma once

#include "Mosaic/Core/Optional.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/SortedMap.hpp"

namespace Mosaic::Network
{
    struct Url final
    {
        String scheme;
        String userinfo;
        String host;
        Optional<int> port;
        String path;
        String query;
        String fragment;
    };

    class UrlUtilities final
    {
    public:
        static Optional<Url> parse(String const& url);

        static bool isValid(String const& url)
        {
            return parse(url).hasValue();
        }

        static String urlEncode(String const& input);

        static String buildQueryString(SortedMap<String, String> const& parameters);
    };
}


