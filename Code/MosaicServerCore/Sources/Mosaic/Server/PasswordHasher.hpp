#pragma once

#include "Mosaic/Core/Foundation.hpp"

#include <optional>

namespace Mosaic::Server
{
    class PasswordHasher final
    {
    public:
        PasswordHasher();
        ~PasswordHasher() = default;

        PasswordHasher(PasswordHasher const&) = delete;
        PasswordHasher& operator=(PasswordHasher const&) = delete;
        PasswordHasher(PasswordHasher&&) = delete;
        PasswordHasher& operator=(PasswordHasher&&) = delete;

        bool initialize(String const& pepper = {});
        Optional<String> hashPassword(String const& password) const;
        bool verifyPassword(String const& password, String const& encodedHash) const;

    private:
        String pepper;
        bool ready = false;
    };
}
