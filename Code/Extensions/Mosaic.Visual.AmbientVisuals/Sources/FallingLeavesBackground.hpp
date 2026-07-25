#pragma once

#include "AmbientVisualProvider.hpp"

#include "Mosaic/Core/Foundation.hpp"

#include <random>

namespace Mosaic
{
    enum class LeafType
    {
        Maple, // Classic 5-pointed maple leaf
        Oak,   // Rounded lobes
        Birch, // Simple oval
        Willow // Long and narrow
    };

    struct Leaf
    {
        ImVec2 position;
        ImVec2 velocity;
        float rotation;      // Current rotation angle
        float rotationSpeed; // Angular velocity
        float size;          // Scale factor
        float life;          // 0.0 to 1.0 (for fade in/out)
        float age;           // Total time alive (for death timing)
        float swayPhase;     // For side-to-side motion
        float flutterPhase;  // For flutter effect
        LeafType type;
        ImU32 color;
        bool falling; // True if falling, false if fluttering
        float mass;   // Affects fall speed and wind resistance
    };

    class FallingLeavesBackground : public AmbientVisual
    {
    public:
        FallingLeavesBackground() = default;
        ~FallingLeavesBackground() override = default;

        // AmbientVisual implementation
        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        struct Settings
        {
            int maxLeaves = 30;
            float spawnRate = 3.0f; // leaves per second
            float minSize = 8.0f;
            float maxSize = 16.0f;
            float gravity = 15.0f;             // downward force
            float airResistance = 0.3f;        // drag coefficient (reduced)
            float windStrength = 20.0f;        // horizontal wind effect
            float windVariation = 0.3f;        // wind randomness
            float rotationVariation = 2.0f;    // rotation speed randomness
            float swayStrength = 15.0f;        // side-to-side drift
            float flutterProbability = 0.001f; // chance per frame to flutter (reduced)
        };

        Settings settings;
        Vector<Leaf> leaves;
        std::mt19937 rng;
        std::uniform_real_distribution<float> floatDist{0.0f, 1.0f};

        ImVec2 currentSize;
        float lastTime = 0.0f;
        float spawnTimer = 0.0f;
        float windPhase = 0.0f; // Global wind variation

        void spawnLeaf();
        void updateLeaf(Leaf& leaf, float deltaTime);
        void drawLeaf(ImDrawList* drawList, const Leaf& leaf);

        // Leaf drawing functions
        void drawMapleLeaf(ImDrawList* drawList, ImVec2 center, float size, ImU32 color, float rotation);
        void drawOakLeaf(ImDrawList* drawList, ImVec2 center, float size, ImU32 color, float rotation);
        void drawBirchLeaf(ImDrawList* drawList, ImVec2 center, float size, ImU32 color, float rotation);
        void drawWillowLeaf(ImDrawList* drawList, ImVec2 center, float size, ImU32 color, float rotation);

        ImU32 generateLeafColor(LeafType type);
        LeafType getRandomLeafType();
        bool isOutOfBounds(const Leaf& leaf, ImVec2 const& origin, ImVec2 const& size);

        // Helper for rotated drawing
        ImVec2 rotatePoint(ImVec2 point, ImVec2 center, float angle);
    };

    /// Provider for Falling Leaves workspace effect
    class FallingLeavesBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(FallingLeavesBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Falling Leaves")

    public:
        FallingLeavesBackgroundProvider() = default;
        ~FallingLeavesBackgroundProvider() override = default;

        bool supportsForegroundMode() const override
        {
            return true;
        }

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<FallingLeavesBackground>();
        }
    };
}
