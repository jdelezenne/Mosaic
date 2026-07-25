#include "Mosaic/Network/DnsClient.hpp"

#if defined(__APPLE__) || defined(__linux__)
#include <arpa/nameser.h>
#include <arpa/nameser_compat.h>
#include <netdb.h>
#include <netinet/in.h>
#include <resolv.h>
#endif

#include <algorithm>
#include <cstring>

namespace Mosaic::Network
{
    static bool parseMxAnswer(unsigned char const* answer, int len, Vector<MxRecord>& out)
    {
#if defined(__APPLE__) || defined(__linux__)
        ns_msg handle;
        if (ns_initparse(answer, len, &handle) < 0)
            return false;

        int count = ns_msg_count(handle, ns_s_an);
        for (int i = 0; i < count; ++i)
        {
            ns_rr rr;
            if (ns_parserr(&handle, ns_s_an, i, &rr) != 0)
                continue;
            if (ns_rr_type(rr) != ns_t_mx)
                continue;
            const unsigned char* rdata = ns_rr_rdata(rr);
            int pref = (rdata[0] << 8) | rdata[1];
            char host[1024];
            if (dn_expand(ns_msg_base(handle), ns_msg_end(handle), rdata + 2, host, sizeof(host)) < 0)
                continue;
            MxRecord rec;
            rec.preference = pref;
            rec.exchange = host;
            // strip trailing dot
            if (!rec.exchange.isEmpty() && rec.exchange.back() == '.')
                rec.exchange.removeLast();
            out.append(rec);
        }
        std::sort(out.begin(), out.end(), [](MxRecord const& a, MxRecord const& b)
                  {
                      return a.preference < b.preference;
                  });
        return !out.isEmpty();
#else
        (void)answer;
        (void)len;
        (void)out;
        return false;
#endif
    }

    bool DnsClient::resolveMx(String const& domain, Vector<MxRecord>& outRecords)
    {
#if defined(__APPLE__) || defined(__linux__)
        unsigned char answer[64 * 1024];
        int len = res_search(domain.asPointer(), ns_c_in, ns_t_mx, answer, sizeof(answer));
        if (len < 0)
            return false;
        return parseMxAnswer(answer, len, outRecords);
#else
        (void)domain;
        (void)outRecords;
        return false;
#endif
    }
}
