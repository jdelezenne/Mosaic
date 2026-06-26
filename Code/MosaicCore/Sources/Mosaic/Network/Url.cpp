#include "Mosaic/Network/Url.hpp"

#include "Mosaic/Core/StringUtilities.hpp"
#include <iomanip>
#include <sstream>

namespace Mosaic::Network
{
    Optional<Url> UrlUtilities::parse(String const& url)
    {
        Url out;
        auto schemeSep = url.firstIndexOf(':');
        if (!schemeSep.hasValue())
        {
            return std::nullopt;
        }
        out.scheme = url.substring(0, *schemeSep);
        // authority
        usize pos = static_cast<usize>(*schemeSep) + 1;
        bool hasAuthority = url.substring(pos).startsWith("//");
        if (hasAuthority)
        {
            pos += 2;
            usize authEnd = url.getCount();
            auto qPos = url.firstIndexOf('?', pos);
            if (qPos.hasValue())
            {
                authEnd = std::min<usize>(authEnd, *qPos);
            }
            auto fPos = url.firstIndexOf('#', pos);
            if (fPos.hasValue())
            {
                authEnd = std::min<usize>(authEnd, *fPos);
            }
            auto pPos = url.firstIndexOf('/', pos);
            if (pPos.hasValue())
            {
                authEnd = std::min<usize>(authEnd, *pPos);
            }

            String authority = url.substring(pos, authEnd - pos);
            auto atPos = authority.firstIndexOf('@');
            String hostport = atPos.hasValue() ? authority.substring(*atPos + 1) : authority;
            if (atPos.hasValue())
            {
                out.userinfo = authority.substring(0, *atPos);
            }

            if (hostport.startsWith('['))
            {
                auto rb = hostport.firstIndexOf(']');
                if (!rb.hasValue())
                {
                    return std::nullopt;
                }
                out.host = hostport.substring(1, *rb - 1);
                if (*rb + 1 < hostport.getCount() && hostport[*rb + 1] == ':')
                {
                    String portStr = hostport.substring(*rb + 2);
                    auto portOpt = StringUtilities::tryParseInt32(portStr);

                    if (!portOpt.hasValue())
                    {
                        return std::nullopt;
                    }
                    out.port = *portOpt;
                }
            }
            else
            {
                auto colon = hostport.firstIndexOf(':');
                if (colon.hasValue())
                {
                    out.host = hostport.substring(0, *colon);
                    String portStr = hostport.substring(*colon + 1);
                    auto portOpt = StringUtilities::tryParseInt32(portStr);

                    if (!portOpt.hasValue())
                    {
                        return std::nullopt;
                    }
                    out.port = *portOpt;
                }
                else
                {
                    out.host = hostport;
                }
            }
            pos = authEnd;
        }
        // path
        usize pathEnd = url.getCount();
        auto qPos2 = url.firstIndexOf('?', pos);
        if (qPos2.hasValue())
        {
            pathEnd = std::min<usize>(pathEnd, *qPos2);
        }
        auto fPos2 = url.firstIndexOf('#', pos);
        if (fPos2.hasValue())
        {
            pathEnd = std::min<usize>(pathEnd, *fPos2);
        }
        out.path = url.substring(pos, pathEnd - pos);
        pos = pathEnd;
        // query
        if (pos < url.getCount() && url[pos] == '?')
        {
            usize qStart = pos + 1;
            usize qEnd = url.getCount();
            auto fPos3 = url.firstIndexOf('#', qStart);
            if (fPos3.hasValue())
            {
                qEnd = *fPos3;
            }
            out.query = url.substring(qStart, qEnd - qStart);
            pos = qEnd;
        }
        // fragment
        if (pos < url.getCount() && url[pos] == '#')
        {
            out.fragment = url.substring(pos + 1);
        }
        if (out.scheme.isEmpty())
        {
            return std::nullopt;
        }
        if ((out.scheme == "http" || out.scheme == "https") && out.host.isEmpty())
        {
            return std::nullopt;
        }
        return out;
    }
}

namespace Mosaic::Network
{
    String UrlUtilities::urlEncode(String const& input)
    {
        std::ostringstream escaped;
        escaped.fill('0');
        escaped << std::hex;

        for (char c : input)
        {
            if (std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' || c == '.' || c == '~')
            {
                escaped << c;
            }
            else
            {
                escaped << std::uppercase;
                escaped << '%' << std::setw(2) << static_cast<int>(static_cast<unsigned char>(c));
                escaped << std::nouppercase;
            }
        }
        return escaped.str();
    }

    String UrlUtilities::buildQueryString(SortedMap<String, String> const& parameters)
    {
        if (parameters.isEmpty())
        {
            return "";
        }
        std::ostringstream query;
        bool first = true;
        for (auto const& kv : parameters)
        {
            if (!first)
            {
                query << "&";
            }
            query << urlEncode(kv.first) << "=" << urlEncode(kv.second);
            first = false;
        }
        return query.str();
    }
}
