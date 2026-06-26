#pragma once

#include "AmbientVisualProvider.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"

#include <random>

namespace Mosaic
{
    struct MatrixColumn
    {
        float x;                 // Column position
        float headY;             // Position of the leading character
        float speed;             // Fall speed
        float trailLength;       // Length of the character trail
        Vector<char> characters; // Characters in this column
        Vector<float> charAges;  // Age of each character (for fading)
        float spawnTimer;        // Time until next character spawn
        float spawnDelay;        // Delay between character spawns
        bool isActive;           // Whether this column is currently dropping
        float pauseTimer;        // Timer for pausing between drops
        float nextPauseDelay;    // Delay until next pause
    };

    class MatrixRainBackground : public AmbientVisual
    {
    public:
        MatrixRainBackground() = default;
        ~MatrixRainBackground() override = default;

        // AmbientVisual implementation
        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        struct Settings
        {
            float columnSpacing = 12.0f;     // Space between columns
            float minSpeed = 200.0f;         // Minimum fall speed
            float maxSpeed = 400.0f;         // Maximum fall speed
            float minTrailLength = 40.0f;    // Minimum trail length
            float maxTrailLength = 80.0f;    // Maximum trail length
            float characterSpacing = 16.0f;  // Vertical space between characters
            float spawnRate = 15.0f;         // Character spawn rate per column (much faster!)
            float pauseProbability = 0.002f; // Chance per frame to pause a column
            float minPauseTime = 0.5f;       // Minimum pause time
            float maxPauseTime = 2.0f;       // Maximum pause time
            float fadeSpeed = 0.5f;          // How fast characters fade out (slower = longer trails)
            float glitchChance = 0.01f;      // Chance for character changes (glitch effect)
        };

        Settings settings;
        Vector<MatrixColumn> columns;
        std::mt19937 rng;
        std::uniform_real_distribution<float> floatDist{0.0f, 1.0f};
        std::uniform_int_distribution<int> charDist;

        // Character sets for the Matrix effect (ASCII only)
        static constexpr const char* matrixChars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:-+*=<>[]{}()!@#$%^&|\\/?~`";

        ImVec2 currentSize;
        float lastTime = 0.0f;
        float fontSize = 12.0f;

        void initializeColumns();
        void updateColumn(MatrixColumn& column, float deltaTime);
        void spawnCharacterInColumn(MatrixColumn& column);
        void renderColumn(ImDrawList* drawList, const MatrixColumn& column, ImVec2 const& origin);
        char getRandomCharacter();
        ImU32 getCharacterColor(float age, bool isHead = false);
        void glitchCharacter(MatrixColumn& column, int charIndex);
    };

    /// Provider for MatrixRain workspace effect
    class MatrixRainProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(MatrixRainProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Matrix Rain")

    public:
        MatrixRainProvider() = default;
        ~MatrixRainProvider() override = default;

        // AmbientVisualProvider interface
        bool supportsForegroundMode() const override
        {
            return true;
        }

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<MatrixRainBackground>();
        }
    };
}
