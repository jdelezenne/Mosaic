#pragma once

#include "Mosaic/Core/Common.hpp"
#include "Mosaic/Core/Pointers.hpp"

#include <mutex>

/// @brief Singleton pattern

/// @brief Macro for simple thread-safe singleton pattern
/// @details Thread-safe with a static local variable
/// @param Type The name of the class to make a singleton
#define MOSAIC_SINGLETON(Type) \
public:                        \
    static Type& get()         \
    {                          \
        static Type instance;  \
        return instance;       \
    }                          \
                               \
private:                       \
    Type() = default;          \
    ~Type() = default;         \
    MOSAIC_NON_COPYABLE_NON_MOVABLE(Type)

/// @brief Macro for thread-safe singleton with lazy initialization and mutex protection
/// @details Uses double-checked locking pattern with mutex for extra thread safety
/// @param Type The name of the class to make a singleton
/// @note Requires static member definitions in .cpp file:
///       std::mutex Type::instanceMutex;
///       std::unique_ptr<Type> Type::instance;
#define MOSAIC_THREAD_SAFE_SINGLETON(Type)                \
public:                                                   \
    static Type& get()                                    \
    {                                                     \
        std::lock_guard<std::mutex> lock(instanceMutex);  \
        if (!instance)                                    \
        {                                                 \
            instance = std::unique_ptr<Type>(new Type()); \
        }                                                 \
        return *instance;                                 \
    }                                                     \
    ~Type() = default;                                    \
                                                          \
private:                                                  \
    Type() = default;                                     \
    static std::mutex instanceMutex;                      \
    static std::unique_ptr<Type> instance;                \
    MOSAIC_NON_COPYABLE_NON_MOVABLE(Type)

/// @brief Helper macro to define static members for MOSAIC_THREAD_SAFE_SINGLETON
/// @details Use this in the .cpp file to define the required static members
/// @param Type The name of the singleton class
#define MOSAIC_THREAD_SAFE_SINGLETON_IMPL(Type) \
    std::mutex Type::instanceMutex;             \
    std::unique_ptr<Type> Type::instance;
