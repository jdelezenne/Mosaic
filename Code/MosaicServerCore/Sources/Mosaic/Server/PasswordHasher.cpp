#include "Mosaic/Server/PasswordHasher.hpp"

#include <sodium.h>

namespace Mosaic::Server
{
    PasswordHasher::PasswordHasher()
    {
    }

    bool PasswordHasher::initialize(String const& p)
    {
        if (sodium_init() < 0)
        {
            return false;
        }

        pepper = p;
        ready = true;
        return true;
    }

    Optional<String> PasswordHasher::hashPassword(String const& password) const
    {
        if (!ready)
        {
            return std::nullopt;
        }

        String input = password;
        if (!pepper.isEmpty())
        {
            input.append(pepper);
        }

        char out[crypto_pwhash_STRBYTES] = {};
        int rc = crypto_pwhash_str(
            out,
            input.asPointer(),
            static_cast<uint64>(input.getCount()),
            crypto_pwhash_OPSLIMIT_INTERACTIVE,
            crypto_pwhash_MEMLIMIT_INTERACTIVE);
        if (rc != 0)
        {
            return std::nullopt;
        }
        return String(out);
    }

    bool PasswordHasher::verifyPassword(String const& password, String const& encodedHash) const
    {
        if (!ready)
        {
            return false;
        }

        String input = password;
        if (!pepper.isEmpty())
        {
            input.append(pepper);
        }

        int rc = crypto_pwhash_str_verify(
            encodedHash.asPointer(),
            input.asPointer(),
            static_cast<uint64>(input.getCount()));
        return rc == 0;
    }
}
