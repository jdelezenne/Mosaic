#pragma once

#include "AmbientVisualProvider.hpp"
#include "AmbientVisualService.hpp"

#include "Mosaic/Core/HashSet.hpp"
#include "Mosaic/Core/String.hpp"
#include "Mosaic/Core/Vector.hpp"
#include "Mosaic/UI/ImageUtilities.hpp"

#include <random>

namespace Mosaic
{
    enum class PetBehavior
    {
        Idle,
        Lying,
        Walking,
        WalkingFast,
        Running,
        Climbing,
        WallGrab,
        Falling,
        ChangingDirection,
        Swipe,
    };

    enum class PetSize
    {
        Tiny,
        Medium,
        Large,
    };

    struct Pet
    {
        String petId;
        String colorVariant; // e.g., "white", "black", "brown", etc.
        ImVec2 position;
        ImVec2 velocity;
        PetBehavior currentBehavior;
        PetBehavior previousBehavior;
        PetBehavior currentAnimationBehavior = PetBehavior::Idle;
        PetBehavior locomotionResumeBehavior = PetBehavior::Idle;
        float behaviorTimer = 0.0f;
        float baseScaleRatio = 1.0f; // Base scale ratio to maintain proportions between pet types
        bool facingLeft = true;
        float animationTime = 0.0f;
        size_t currentFrame = 0;
        // Current animation selection (path into the prewarmed cache)
        String currentAnimPath;
        float gifFpsOverride = 8.0f; // default fps if metadata not available

        // Behavior settings
        float walkSpeed = 18.0f;    // pixels per second (looks natural with 8fps walk)
        float runSpeed = 48.0f;     // pixels per second
        float runFastSpeed = 80.0f; // pixels per second
        float idleDuration = 2.0f;
        float directionChangeDuration = 0.5f;
        // Climbing
        bool climbingLeftWall = true; // true=left edge, false=right edge
        float climbTargetY = 0.0f;    // pixels above bottom
        float climbSpeed = 32.0f;     // pixels per second up/down

        // Path finding
        ImVec2 targetPosition;
        bool hasTarget = false;

        // Mouse interaction
        bool isMouseOver = false;
        bool wasMouseOver = false; // Track previous mouse state for edge detection

        // Fade-in effect
        float fadeInTimer = 1.0f; // seconds remaining for fade-in
        float alpha = 0.0f;       // current alpha value (0.0 = transparent, 1.0 = opaque)

        // Lifespan management
        float lifespanTimer = 0.0f; // seconds until pet disappears
    };

    class PetsBackground : public AmbientVisual
    {
    public:
        PetsBackground() = default;
        ~PetsBackground() override = default;

        // AmbientVisual implementation
        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        struct Settings
        {
            int maxPets = 6;
            float initialSpawnCount = 3.0f;          // spawn this many at start
            float spawnIntervalSeconds = 3.0f;       // seconds between spawns
            float spawnJitterSeconds = 2.0f;         // random +/- jitter
            PetSize globalPetSize = PetSize::Medium; // Global size setting
            bool allowMultipleTypes = true;
            float behaviorChangeInterval = 3.0f; // seconds between behavior changes
            float animationSpeedScale = 1.0f;    // 1.0 = native GIF speed

            // Get scale factor for the current global size setting
            float getGlobalScaleFactor() const
            {
                switch (globalPetSize)
                {
                    case PetSize::Tiny:
                        return 0.6f;
                    case PetSize::Medium:
                        return 1.0f;
                    case PetSize::Large:
                        return 1.4f;
                    default:
                        return 1.0f;
                }
            }

            // Target on-screen height in pixels for uniform sizing
            float getTargetHeightPx() const
            {
                switch (globalPetSize)
                {
                    case PetSize::Tiny:
                        return 48.0f;
                    case PetSize::Medium:
                        return 64.0f;
                    case PetSize::Large:
                        return 96.0f;
                    default:
                        return 64.0f;
                }
            }
        };

        Settings settings;
        Vector<Pet> pets;
        std::mt19937 rng;
        std::uniform_real_distribution<float> floatDist{0.0f, 1.0f};

        // Bitmask of allowed pet types from settings
        uint32 visiblePetsMask = 0xFFFFFFFFu;

        ImVec2 currentSize;
        ImVec2 renderOffset;
        ImVec2 renderSize;
        float lastTime = 0.0f;
        float spawnTimer = 0.0f;

        // Pet management
        void spawnPet();
        void removePet(size_t index);
        bool updatePet(Pet& pet, float deltaTime); // Returns false if pet should be removed
        void renderPet(ImDrawList* drawList, const Pet& pet, ImVec2 const& origin, ImVec2 const& size);

        // Behavior logic
        void updatePetBehavior(Pet& pet, float deltaTime);
        void changePetBehavior(Pet& pet);
        void updatePetMovement(Pet& pet, float deltaTime);
        bool isPetOutOfBounds(const Pet& pet, ImVec2 const& origin, ImVec2 const& size);

        // Animation and texture
        void loadPetTextures(Pet& pet);
        String getPetTexturePath(String const& petId, String const& colorVariant, PetBehavior behavior) const;
        void updatePetAnimation(Pet& pet, float deltaTime);

        // Mouse interaction
        void updateMouseInteraction(ImVec2 const& mousePos);
        bool isMouseOverPet(const Pet& pet, ImVec2 const& mousePos) const;
        void processHoverTransitions();
        void ensurePetAnimation(Pet& pet, PetBehavior behavior);
        PetBehavior getAvailableAnimationFor(Pet const& pet, PetBehavior desired) const;
        bool hasSwipeAnimation(Pet const& pet) const;

        PetBehavior deriveAnimationBehavior(Pet const& pet) const;

        // Texture access
        ImageUtilities::AnimatedTextureData const* getTextureForPath(String const& path) const;

        // Utility
        String getRandomPetId();
        String getRandomColorVariant(String const& petId);
        String getRandomColorVariantExcluding(String const& petId, HashSet<String> const& excludedVariants);
        HashSet<String> getActiveVariantsInUse(String const& petId) const;
        Vector<String> getAvailableColorVariants(String const& petId);
        ImVec2 getRandomSpawnPosition();
        float getBehaviorDuration(PetBehavior behavior);
        float getBehaviorSpeed(Pet const& pet, PetBehavior behavior);

        // Assets index
        void discoverAvailablePets();
        static String toDisplayName(String const& id);
        void buildAssetIndex();
        void prewarmAnimations();
        Vector<String> discoveredPetIds;                                          // stable order for bitmask
        HashMap<String, String> petIdToDir;                                       // id -> relative dir (e.g., Images/cat)
        HashMap<String, String> petIdToDisplayName;                               // id -> display name
        HashMap<String, HashMap<String, HashSet<PetBehavior>>> assetsIndex;       // id -> variant -> behaviors
        HashMap<String, ImageUtilities::AnimatedTextureData> prewarmedAnimations; // fullPath -> texture

        // Icon cache for settings renderer (pet icons)
        mutable HashMap<String, ImageUtilities::TextureData> petIconCache;
    };

    /// Provider for Pets workspace effect
    class PetsBackgroundProvider : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(PetsBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Pets")

    public:
        PetsBackgroundProvider() = default;
        ~PetsBackgroundProvider() override = default;

        bool supportsForegroundMode() const override
        {
            return true;
        }

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<PetsBackground>();
        }
    };
}
