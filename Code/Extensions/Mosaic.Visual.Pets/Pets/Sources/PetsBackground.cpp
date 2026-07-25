#include "PetsBackground.hpp"

#include "Mosaic/Core/Logging.hpp"
#include "Mosaic/Extensions/ExtensionService.hpp"
#include "Mosaic/Extensions/ExtensionSettings.hpp"
#include "Mosaic/Services/ServiceContainer.hpp"
#include "Mosaic/Storage/FileUtilities.hpp"
#include "Mosaic/Storage/Path.hpp"

#include <algorithm>
#include <cctype>

namespace Mosaic
{
    static char const* behaviorToString(PetBehavior b)
    {
        switch (b)
        {
            case PetBehavior::Idle:
                return "Idle";
            case PetBehavior::Lying:
                return "Lying";
            case PetBehavior::Walking:
                return "Walking";
            case PetBehavior::Running:
                return "Running";
            case PetBehavior::WalkingFast:
                return "WalkingFast";
            case PetBehavior::ChangingDirection:
                return "ChangingDirection";
            case PetBehavior::Swipe:
                return "Swipe";
            default:
                return "Unknown";
        }
    }
    bool PetsBackground::initialize()
    {
        {
            String sizeStr = ExtensionSettings::get<String>("pets.globalPetSize");
            if (sizeStr == "tiny")
            {
                settings.globalPetSize = PetSize::Tiny;
            }
            else if (sizeStr == "large")
            {
                settings.globalPetSize = PetSize::Large;
            }
            else
            {
                settings.globalPetSize = PetSize::Medium;
            }

            settings.maxPets = ExtensionSettings::get<int>("pets.maxPets");
            settings.initialSpawnCount = ExtensionSettings::get<float>("pets.initialSpawnCount");
            settings.spawnIntervalSeconds = ExtensionSettings::get<float>("pets.spawnIntervalSeconds");
            settings.spawnJitterSeconds = ExtensionSettings::get<float>("pets.spawnJitterSeconds");
            settings.behaviorChangeInterval = ExtensionSettings::get<float>("pets.behaviorChangeInterval");
            settings.animationSpeedScale = ExtensionSettings::get<float>("pets.animationSpeedScale");
        }

        // Initialize random number generator
        std::random_device rd;
        rng.seed(rd());

        // Discover pets and build assets index (variants and available behaviors per pet)
        discoverAvailablePets();
        buildAssetIndex();
        prewarmAnimations();

        // Load visible pets mask from settings (flags bitfield)
        visiblePetsMask = static_cast<uint32>(ExtensionSettings::get<int>("pets.visiblePets"));

        // Spawn initial pets immediately
        int initial = static_cast<int>(settings.initialSpawnCount);
        for (int i = 0; i < initial && static_cast<int>(pets.getCount()) < settings.maxPets; ++i)
        {
            spawnPet();
        }

        // Set up initial spawn timer with jitter
        spawnTimer = settings.spawnIntervalSeconds + (floatDist(rng) * 2.0f - 1.0f) * settings.spawnJitterSeconds;
        if (spawnTimer < 0.5f)
            spawnTimer = 0.5f;

        return true;
    }

    void PetsBackground::finalize()
    {
        pets.removeAll();
    }

    void PetsBackground::update(ImVec2 const& desiredSize)
    {
        currentSize = desiredSize;
        // Keep renderSize in sync early so hover hit-tests have a valid height/width this frame
        renderSize = desiredSize;

        float currentTime = static_cast<float>(ImGui::GetTime());
        float deltaTime = (lastTime == 0.0f) ? 0.016f : (currentTime - lastTime); // Assume 60fps if first frame
        lastTime = currentTime;

        // Mouse interaction: compute conservative hover bounds even before render
        updateMouseInteraction(ImGui::GetMousePos());

        // Update spawn timer
        spawnTimer -= deltaTime;
        if (spawnTimer <= 0.0f && static_cast<int>(pets.getCount()) < settings.maxPets)
        {
            spawnPet();
            spawnTimer = settings.spawnIntervalSeconds + (floatDist(rng) * 2.0f - 1.0f) * settings.spawnJitterSeconds;
            if (spawnTimer < 0.5f)
                spawnTimer = 0.5f;
        }

        // Global random behavior changes removed; behavior transitions are per-pet via timers

        // Update all pets
        for (size_t i = 0; i < pets.getCount();)
        {
            bool petAlive = updatePet(pets[i], deltaTime);

            // Remove pets that are out of bounds or have expired
            if (!petAlive || isPetOutOfBounds(pets[i], ImVec2(0, 0), currentSize))
            {
                removePet(i);
            }
            else
            {
                ++i;
            }
        }
    }

    void PetsBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        // Store render parameters for mouse detection
        renderOffset = origin;
        renderSize = size;

        // Update mouse interaction now that render bounds are known and process hover transitions
        updateMouseInteraction(ImGui::GetMousePos());
        processHoverTransitions();

        // Render all pets
        for (const auto& pet : pets)
        {
            renderPet(drawList, pet, origin, size);
        }
    }

    void PetsBackground::spawnPet()
    {
        Pet newPet;
        // Choose a pet id that has an available variant not currently in use
        String candidateId = settings.allowMultipleTypes ? getRandomPetId() : (discoveredPetIds.isEmpty() ? String() : discoveredPetIds[0]);
        if (candidateId.isEmpty())
            return;

        auto inUse = getActiveVariantsInUse(candidateId);
        String variant = getRandomColorVariantExcluding(candidateId, inUse);
        if (variant.isEmpty())
        {
            // Try other visible pet ids to avoid duplicates
            for (size_t i = 0; i < discoveredPetIds.getCount(); ++i)
            {
                if ((visiblePetsMask & (1u << (int)i)) == 0u)
                    continue;
                String altId = discoveredPetIds[i];
                if (altId == candidateId)
                    continue;
                auto inUseAlt = getActiveVariantsInUse(altId);
                variant = getRandomColorVariantExcluding(altId, inUseAlt);
                if (!variant.isEmpty())
                {
                    candidateId = altId;
                    break;
                }
            }

            if (variant.isEmpty())
                return; // no available non-duplicate
        }

        newPet.petId = candidateId;
        newPet.colorVariant = variant;
        if (newPet.colorVariant.isEmpty())
        {
            return;
        }
        newPet.position = getRandomSpawnPosition();
        newPet.baseScaleRatio = 1.0f; // uniform sizing baseline
        newPet.facingLeft = floatDist(rng) < 0.5f;
        // Choose initial behavior (bias towards Idle to avoid walking-in-place on spawn)
        {
            float r = floatDist(rng);
            if (r < 0.6f)
                newPet.currentBehavior = PetBehavior::Idle;
            else if (r < 0.85f)
                newPet.currentBehavior = PetBehavior::Walking;
            else
                newPet.currentBehavior = PetBehavior::Running;
        }
        newPet.behaviorTimer = getBehaviorDuration(newPet.currentBehavior);

        // Initialize fade-in effect
        newPet.fadeInTimer = 1.0f; // 1 second fade-in duration
        newPet.alpha = 0.0f;       // Start fully transparent

        // Initialize lifespan with random duration (30-120 seconds)
        newPet.lifespanTimer = 30.0f + floatDist(rng) * 90.0f; // 30-120 seconds

        // Load initial texture
        loadPetTextures(newPet);

        pets.append(std::move(newPet));
        MOSAIC_LOG_DEBUG("PetsBackground", "Spawned new pet '{}' with color {}", newPet.petId, newPet.colorVariant);
    }

    void PetsBackground::removePet(size_t index)
    {
        if (index < pets.getCount())
        {
            pets.removeAt(pets.begin() + index);
        }
    }

    bool PetsBackground::updatePet(Pet& pet, float deltaTime)
    {
        // Update fade-in effect
        if (pet.fadeInTimer > 0.0f)
        {
            pet.fadeInTimer -= deltaTime;
            if (pet.fadeInTimer <= 0.0f)
            {
                pet.fadeInTimer = 0.0f;
                pet.alpha = 1.0f; // Fully opaque
            }
            else
            {
                // Smooth fade-in from 0.0 to 1.0 over 1 second
                pet.alpha = 1.0f - (pet.fadeInTimer / 1.0f);
            }
        }

        // Update lifespan timer and apply fade-out near end
        pet.lifespanTimer -= deltaTime;
        if (pet.lifespanTimer <= 0.0f)
        {
            return false; // Pet should be removed
        }
        else
        {
            float const fadeOutDuration = 1.0f;
            if (pet.lifespanTimer < fadeOutDuration)
            {
                float fade = std::max(0.0f, pet.lifespanTimer / fadeOutDuration);
                pet.alpha = std::min(pet.alpha, fade);
            }
        }

        // Hover transitions handled after mouse hit-test in render()

        if (pet.currentBehavior != PetBehavior::Swipe)
        {
            // Only timed behaviors decrement the behavior timer
            bool usesTimer =
                (pet.currentBehavior == PetBehavior::Idle) ||
                (pet.currentBehavior == PetBehavior::Lying) ||
                (pet.currentBehavior == PetBehavior::Walking) ||
                (pet.currentBehavior == PetBehavior::Running) ||
                (pet.currentBehavior == PetBehavior::WalkingFast) ||
                (pet.currentBehavior == PetBehavior::ChangingDirection) ||
                (pet.currentBehavior == PetBehavior::WallGrab);

            if (usesTimer)
            {
                pet.behaviorTimer -= deltaTime;
                if (pet.behaviorTimer <= 0.0f)
                {
                    // When grabbing a wall, do NOT pick a random behavior.
                    // Let updatePetBehavior transition to Falling first.
                    if (pet.currentBehavior != PetBehavior::WallGrab)
                    {
                        changePetBehavior(pet);
                    }
                }
            }

            updatePetBehavior(pet, deltaTime);
            updatePetMovement(pet, deltaTime);
            // Ensure animation matches the logical behavior state
            ensurePetAnimation(pet, pet.currentBehavior);
            updatePetAnimation(pet, deltaTime);
        }
        else
        {
            // Swipe has no movement; freeze velocity and advance animation time
            pet.velocity.x = 0.0f;
            ensurePetAnimation(pet, PetBehavior::Swipe);
            updatePetAnimation(pet, deltaTime);
        }

        return true;
    }

    void PetsBackground::renderPet(ImDrawList* drawList, const Pet& pet, ImVec2 const& offset, ImVec2 const& size)
    {
        auto tex = getTextureForPath(pet.currentAnimPath);
        if (tex == nullptr || !tex->isLoaded())
        {
            return;
        }

        uint32 textureId = tex->getFrameTexture(pet.currentFrame);
        if (textureId == 0)
        {
            return;
        }

        int width = tex->getWidth();
        int height = tex->getHeight();

        if (width <= 0 || height <= 0)
        {
            return;
        }

        // Calculate uniform display size using target height
        float targetHeight = settings.getTargetHeightPx();
        float scale = targetHeight / static_cast<float>(height);
        float displayWidth = static_cast<float>(width) * scale;
        float displayHeight = static_cast<float>(height) * scale;

        // Calculate position: bottom aligned to render region bottom, with vertical offset (position.y is height above bottom)
        ImVec2 renderPos(pet.position.x + offset.x, 0.0f);
        float yFromBottom = pet.position.y;
        if (yFromBottom < 0.0f)
            yFromBottom = 0.0f;
        renderPos.y = offset.y + size.y - displayHeight - yFromBottom;

        // Handle horizontal flipping
        // For climbing/grab, assets are authored for the right wall; flip when on the left wall
        bool flipHoriz = pet.facingLeft;
        if (pet.currentAnimationBehavior == PetBehavior::Climbing || pet.currentAnimationBehavior == PetBehavior::WallGrab)
            flipHoriz = pet.climbingLeftWall;
        ImVec2 uv0 = flipHoriz ? ImVec2(1.0f, 0.0f) : ImVec2(0.0f, 0.0f);
        ImVec2 uv1 = flipHoriz ? ImVec2(0.0f, 1.0f) : ImVec2(1.0f, 1.0f);

        // Render the pet with alpha blending for fade-in effect
        ImU32 tint = IM_COL32(255, 255, 255, static_cast<int>(pet.alpha * 255.0f)); // White with alpha
        drawList->AddImage(
            reinterpret_cast<void*>(static_cast<intptr_t>(textureId)),
            renderPos,
            ImVec2(renderPos.x + displayWidth, renderPos.y + displayHeight),
            uv0,
            uv1,
            tint);
    }

    void PetsBackground::updatePetBehavior(Pet& pet, float deltaTime)
    {
        // Behavior-specific updates
        switch (pet.currentBehavior)
        {
            case PetBehavior::Idle:
            case PetBehavior::Lying:
                // Occasional small wiggle could be added here
                break;

            case PetBehavior::Walking:
            case PetBehavior::Running:
            case PetBehavior::WalkingFast:
                // Movement is handled in updatePetMovement
                break;

            case PetBehavior::Climbing:
            {
                // Align to wall horizontally based on current texture size
                int width = 0, height = 0;
                if (auto t = getTextureForPath(pet.currentAnimPath))
                {
                    width = t->getWidth();
                    height = t->getHeight();
                }
                if (width > 0 && height > 0)
                {
                    float targetHeight = settings.getTargetHeightPx();
                    float scale = targetHeight / static_cast<float>(height);
                    float displayWidth = static_cast<float>(width) * scale;
                    pet.position.x = pet.climbingLeftWall ? 0.0f : std::max(0.0f, currentSize.x - displayWidth);
                }

                // Move vertically towards target
                float dir = (pet.position.y > pet.climbTargetY) ? -1.0f : 1.0f;
                pet.velocity.x = 0.0f;
                pet.velocity.y = dir * pet.climbSpeed;
                pet.position.y += pet.velocity.y * deltaTime;

                // Reached target -> wall grab
                bool reached = (dir < 0.0f && pet.position.y <= pet.climbTargetY) || (dir > 0.0f && pet.position.y >= pet.climbTargetY);
                if (reached)
                {
                    pet.position.y = pet.climbTargetY;
                    pet.currentBehavior = PetBehavior::WallGrab;
                    pet.behaviorTimer = 0.8f + floatDist(rng) * 1.2f;
                    ensurePetAnimation(pet, PetBehavior::WallGrab);
                }
                break;
            }

            case PetBehavior::WallGrab:
                // Stick to wall; when timer runs out, start falling
                pet.velocity.x = 0.0f;
                pet.velocity.y = 0.0f;
                if (pet.behaviorTimer <= 0.0f)
                {
                    pet.currentBehavior = PetBehavior::Falling;
                    ensurePetAnimation(pet, PetBehavior::Falling);
                }
                break;

            case PetBehavior::Falling:
                // Fall vertically down from wall grab
                pet.velocity.x = 0.0f;
                pet.velocity.y = pet.climbSpeed * 1.5f;
                pet.position.y = std::max(0.0f, pet.position.y - pet.velocity.y * deltaTime);
                if (pet.position.y <= 0.0f)
                {
                    pet.position.y = 0.0f;
                    // After falling, park in Idle and allow random transitions again next tick
                    pet.currentBehavior = PetBehavior::Idle;
                    pet.behaviorTimer = getBehaviorDuration(PetBehavior::Idle);
                    ensurePetAnimation(pet, PetBehavior::Idle);
                }
                break;

            case PetBehavior::ChangingDirection:
                // Slow down and prepare to change direction
                pet.velocity.x *= 0.9f;
                if (std::abs(pet.velocity.x) < 10.0f)
                {
                    // Choose new direction
                    pet.facingLeft = floatDist(rng) < 0.5f;
                    pet.velocity.x = pet.facingLeft ? -pet.walkSpeed : pet.walkSpeed;
                    pet.currentBehavior = PetBehavior::Walking;
                    pet.behaviorTimer = getBehaviorDuration(PetBehavior::Walking);
                }
                break;

            case PetBehavior::Swipe:
                // No movement during swipe animation
                pet.velocity.x = 0.0f;
                break;
        }
    }

    void PetsBackground::changePetBehavior(Pet& pet)
    {
        pet.previousBehavior = pet.currentBehavior;

        // Randomly select new behavior (include optional Lying/Climbing when available)
        float rand = floatDist(rng);
        bool canLie = false;
        bool canClimb = false;
        {
            auto itType = assetsIndex.find(pet.petId);
            if (itType != assetsIndex.end())
            {
                auto itVar = itType->second.find(pet.colorVariant);
                if (itVar != itType->second.end())
                {
                    canLie = itVar->second.getCount(PetBehavior::Lying) > 0;
                    canClimb = itVar->second.getCount(PetBehavior::Climbing) > 0 && itVar->second.getCount(PetBehavior::WallGrab) > 0;
                }
            }
        }

        if (rand < (canLie ? 0.25f : 0.4f))
        {
            pet.currentBehavior = PetBehavior::Idle;
        }
        else if (canLie && rand < 0.35f)
        {
            pet.currentBehavior = PetBehavior::Lying;
        }
        else if (canClimb && rand < 0.55f)
        {
            // Initialize climbing state
            pet.climbingLeftWall = (floatDist(rng) < 0.5f);
            float h = std::max(0.0f, renderSize.y);
            float minY = h * 0.2f;
            float maxY = h * 0.8f;
            pet.climbTargetY = minY + (maxY - minY) * floatDist(rng);
            pet.currentBehavior = PetBehavior::Climbing;
        }
        else if (rand < 0.85f)
        {
            pet.currentBehavior = PetBehavior::Walking;
        }
        else
        {
            pet.currentBehavior = PetBehavior::Running;
        }

        pet.behaviorTimer = getBehaviorDuration(pet.currentBehavior);

        // Ensure appropriate animation for new behavior and reset anim time
        ensurePetAnimation(pet, pet.currentBehavior);
    }

    void PetsBackground::updatePetMovement(Pet& pet, float deltaTime)
    {
        float speed = getBehaviorSpeed(pet, pet.currentBehavior);

        switch (pet.currentBehavior)
        {
            case PetBehavior::Idle:
            case PetBehavior::Lying:
            case PetBehavior::WallGrab:
                pet.velocity.x = 0.0f;
                break;

            case PetBehavior::Walking:
            case PetBehavior::Running:
            case PetBehavior::WalkingFast:
            {
                // Move in current direction
                pet.velocity.x = pet.facingLeft ? -speed : speed;
                pet.position.x += pet.velocity.x * deltaTime;

                // Bounce off screen edges based on uniform size
                float targetHeight = settings.getTargetHeightPx();
                int tw = 0, th = 0;
                if (auto t = getTextureForPath(pet.currentAnimPath))
                {
                    tw = t->getWidth();
                    th = t->getHeight();
                }
                float scale = (th > 0) ? targetHeight / static_cast<float>(th) : 1.0f;
                float totalWidth = static_cast<float>(tw) * scale;
                if (pet.position.x < 0)
                {
                    pet.position.x = 0;
                    pet.facingLeft = false;
                    pet.velocity.x = speed;
                }
                else if (pet.position.x + totalWidth > currentSize.x)
                {
                    pet.position.x = currentSize.x - totalWidth;
                    pet.facingLeft = true;
                    pet.velocity.x = -speed;
                }

                // Enforce animation-behavior consistency based on motion
                float const moveEps = 1.0f;
                bool const isMoving = std::abs(pet.velocity.x) > moveEps;
                if (!isMoving)
                {
                    if (pet.currentBehavior == PetBehavior::Walking ||
                        pet.currentBehavior == PetBehavior::Running ||
                        pet.currentBehavior == PetBehavior::WalkingFast)
                    {
                        pet.currentBehavior = PetBehavior::Idle;
                        pet.behaviorTimer = getBehaviorDuration(PetBehavior::Idle);
                        ensurePetAnimation(pet, PetBehavior::Idle);
                    }
                }
                else if (pet.currentBehavior == PetBehavior::Idle)
                {
                    pet.currentBehavior = PetBehavior::Walking;
                    pet.behaviorTimer = getBehaviorDuration(PetBehavior::Walking);
                    ensurePetAnimation(pet, PetBehavior::Walking);
                }
                break;
            }

            case PetBehavior::ChangingDirection:
                // handled in updatePetBehavior
                break;

            case PetBehavior::Climbing:
            case PetBehavior::Falling:
            case PetBehavior::Swipe:
                // no movement
                break;
        }
    }

    bool PetsBackground::isPetOutOfBounds(const Pet& pet, ImVec2 const& origin, ImVec2 const& size)
    {
        // Pets are removed if they're too far outside the visible area
        float targetHeight = settings.getTargetHeightPx();
        int w = 0, h = 0;
        if (auto t = getTextureForPath(pet.currentAnimPath))
        {
            w = t->getWidth();
            h = t->getHeight();
        }
        float scale = (h > 0) ? targetHeight / static_cast<float>(h) : 1.0f;
        float petWidth = static_cast<float>(w) * scale;
        float petHeight = static_cast<float>(h) * scale;

        return (pet.position.x + petWidth < origin.x - 100.0f) ||
               (pet.position.x > origin.x + size.x + 100.0f) ||
               (pet.position.y + petHeight < origin.y - 100.0f) ||
               (pet.position.y > origin.y + size.y + 100.0f);
    }

    void PetsBackground::loadPetTextures(Pet& pet)
    {
        auto* extSvc = tryGetService<ExtensionService>();
        Path const baseDir = extSvc ? Path(extSvc->getExtensionPath(MOSAIC_EXTENSION_NAME)) : Path();

        auto itDir = petIdToDir.find(pet.petId);
        if (itDir == petIdToDir.end())
            return;
        String petDir = itDir->second;

        String const colorVariant = pet.colorVariant;

        // Determine behavior suffix and track animation behavior
        String behaviorSuffix = "idle";
        PetBehavior animationBehavior = PetBehavior::Idle;
        switch (pet.currentBehavior)
        {
            case PetBehavior::Idle:
                behaviorSuffix = "idle";
                animationBehavior = PetBehavior::Idle;
                break;
            case PetBehavior::Lying:
                behaviorSuffix = "lie";
                animationBehavior = PetBehavior::Lying;
                break;
            case PetBehavior::Walking:
                behaviorSuffix = "walk";
                animationBehavior = PetBehavior::Walking;
                break;
            case PetBehavior::WalkingFast:
                behaviorSuffix = "walk_fast";
                animationBehavior = PetBehavior::WalkingFast;
                break;
            case PetBehavior::Running:
                behaviorSuffix = "run";
                animationBehavior = PetBehavior::Running;
                break;
            case PetBehavior::Climbing:
                behaviorSuffix = "wallclimb";
                animationBehavior = PetBehavior::Climbing;
                break;
            case PetBehavior::WallGrab:
                behaviorSuffix = "wallgrab";
                animationBehavior = PetBehavior::WallGrab;
                break;
            case PetBehavior::Falling:
                behaviorSuffix = "fall_from_grab";
                animationBehavior = PetBehavior::Falling;
                break;
            case PetBehavior::Swipe:
                behaviorSuffix = "swipe";
                animationBehavior = PetBehavior::Swipe;
                break;
            case PetBehavior::ChangingDirection:
                behaviorSuffix = "walk";
                animationBehavior = PetBehavior::Walking;
                break;
        }

        // Use the pet's color variant to construct the correct filename
        Path fullPath = baseDir / Path(petDir) / (colorVariant + "_" + behaviorSuffix + "_8fps.gif");
        pet.currentAnimPath = fullPath.string();
        MOSAIC_LOG_DEBUG(
            "PetsBackground",
            "Loaded animation: behavior={} file='{}' frames={}",
            behaviorToString(animationBehavior),
            fullPath.string(),
            (int)(getTextureForPath(pet.currentAnimPath) ? getTextureForPath(pet.currentAnimPath)->getFrameCount() : 0));
        pet.currentAnimationBehavior = animationBehavior;
        pet.animationTime = 0.0f;
        pet.currentFrame = 0;
    }

    void PetsBackground::prewarmAnimations()
    {
        prewarmedAnimations.removeAll();
        auto* extSvc = tryGetService<ExtensionService>();
        Path const baseDir = extSvc ? Path(extSvc->getExtensionPath(MOSAIC_EXTENSION_NAME)) : Path();
        for (auto const& [petId, variants] : assetsIndex)
        {
            auto itDir = petIdToDir.find(petId);
            if (itDir == petIdToDir.end())
                continue;
            String const& petDir = itDir->second;

            for (auto const& [variant, behaviors] : variants)
            {
                auto tryLoad = [&](PetBehavior b, char const* suffix)
                {
                    if (behaviors.getCount(b) == 0)
                        return;
                    Path fullPath = baseDir / Path(petDir) / (variant + String("_") + suffix + "_8fps.gif");
                    auto& tex = prewarmedAnimations[fullPath.string()];
                    ImageUtilities::ensureAnimatedTextureLoaded(tex, fullPath.string());
                };
                tryLoad(PetBehavior::Idle, "idle");
                tryLoad(PetBehavior::Walking, "walk");
                tryLoad(PetBehavior::Running, "run");
                tryLoad(PetBehavior::WalkingFast, "walk_fast");
                tryLoad(PetBehavior::Swipe, "swipe");
                tryLoad(PetBehavior::Lying, "lie");
                tryLoad(PetBehavior::Climbing, "wallclimb");
                tryLoad(PetBehavior::WallGrab, "wallgrab");
                tryLoad(PetBehavior::Falling, "fall_from_grab");
            }
        }
    }

    ImageUtilities::AnimatedTextureData const* PetsBackground::getTextureForPath(String const& path) const
    {
        auto it = prewarmedAnimations.find(path);
        if (it == prewarmedAnimations.end())
            return nullptr;
        return &it->second;
    }

    String PetsBackground::getPetTexturePath(String const& petId, String const& colorVariant, PetBehavior behavior) const
    {
        auto* extSvc2 = tryGetService<ExtensionService>();
        Path const baseDir2 = extSvc2 ? Path(extSvc2->getExtensionPath(MOSAIC_EXTENSION_NAME)) : Path();

        auto it = petIdToDir.find(petId);
        if (it == petIdToDir.end())
            return "";
        String petDir = it->second;

        String behaviorSuffix = "idle";
        switch (behavior)
        {
            case PetBehavior::Idle:
                behaviorSuffix = "idle";
                break;
            case PetBehavior::Lying:
                behaviorSuffix = "lie";
                break;
            case PetBehavior::Walking:
                behaviorSuffix = "walk";
                break;
            case PetBehavior::Running:
                behaviorSuffix = "run";
                break;
            case PetBehavior::WalkingFast:
                behaviorSuffix = "walk_fast";
                break;
            case PetBehavior::Climbing:
                behaviorSuffix = "wallclimb";
                break;
            case PetBehavior::WallGrab:
                behaviorSuffix = "wallgrab";
                break;
            case PetBehavior::Falling:
                behaviorSuffix = "fall_from_grab";
                break;
            case PetBehavior::Swipe:
                behaviorSuffix = "swipe";
                break;
            case PetBehavior::ChangingDirection:
                behaviorSuffix = "walk";
                break;
        }

        return (baseDir2 / Path(petDir) / (colorVariant + "_" + behaviorSuffix + "_8fps.gif")).string();
    }

    void PetsBackground::updatePetAnimation(Pet& pet, float deltaTime)
    {
        // Update animation time with speed scale
        pet.animationTime += deltaTime * 1000.0f * settings.animationSpeedScale; // milliseconds

        // Determine frame based on time and gif frame count
        auto tex = getTextureForPath(pet.currentAnimPath);
        int const frameCount = tex ? tex->getFrameCount() : 0;
        if (frameCount <= 0)
            return;

        // Approximate to 8 fps based on assets naming (or stick to pet.gifFpsOverride)
        float const frameDurationMs = 1000.0f / std::max(1.0f, pet.gifFpsOverride);
        pet.currentFrame = static_cast<size_t>((pet.animationTime / frameDurationMs)) % static_cast<size_t>(frameCount);
    }

    void PetsBackground::updateMouseInteraction(ImVec2 const& mousePos)
    {
        for (auto& pet : pets)
        {
            pet.isMouseOver = isMouseOverPet(pet, mousePos);
        }
    }

    void PetsBackground::processHoverTransitions()
    {
        for (auto& pet : pets)
        {
            bool const justEntered = pet.isMouseOver && !pet.wasMouseOver;
            bool const justLeft = !pet.isMouseOver && pet.wasMouseOver;
            if (justEntered)
            {
                pet.previousBehavior = pet.currentBehavior;
                pet.locomotionResumeBehavior = (pet.currentBehavior == PetBehavior::Swipe) ? PetBehavior::Idle : pet.currentBehavior;
                pet.currentBehavior = PetBehavior::Swipe;
                pet.currentAnimationBehavior = static_cast<PetBehavior>(-1);
                ensurePetAnimation(pet, PetBehavior::Swipe);
                pet.animationTime = 0.0f;
                pet.currentFrame = 0;
            }
            else if (justLeft)
            {
                if (pet.currentBehavior == PetBehavior::Swipe)
                {
                    pet.currentBehavior = pet.locomotionResumeBehavior;
                    ensurePetAnimation(pet, pet.currentBehavior);
                }
            }
            pet.wasMouseOver = pet.isMouseOver;
        }
    }

    bool PetsBackground::isMouseOverPet(const Pet& pet, ImVec2 const& mousePos) const
    {
        auto tex = getTextureForPath(pet.currentAnimPath);
        if (tex == nullptr || !tex->isLoaded() || tex->getFrameCount() == 0)
            return false;

        int width = tex->getWidth();
        int height = tex->getHeight();
        if (width <= 0 || height <= 0)
            return false;

        // Calculate pet's screen bounds with uniform scaling (target height)
        float targetHeight = settings.getTargetHeightPx();
        float scale = targetHeight / static_cast<float>(height);
        float displayWidth = static_cast<float>(width) * scale;
        float displayHeight = static_cast<float>(height) * scale;

        // Pet bottom aligned to effect region bottom (use stored render parameters)
        ImVec2 petPos = pet.position;
        petPos.x += renderOffset.x;
        petPos.y = renderOffset.y + renderSize.y - displayHeight;

        return (mousePos.x >= petPos.x &&
                mousePos.x <= petPos.x + displayWidth &&
                mousePos.y >= petPos.y &&
                mousePos.y <= petPos.y + displayHeight);
    }

    void PetsBackground::ensurePetAnimation(Pet& pet, PetBehavior behavior)
    {
        PetBehavior requested = getAvailableAnimationFor(pet, behavior);
        auto tex2 = getTextureForPath(pet.currentAnimPath);
        bool const alreadyLoaded = (pet.currentAnimationBehavior == requested && tex2 != nullptr && tex2->isLoaded() && tex2->getFrameCount() > 0);

        if (!alreadyLoaded)
        {
            PetBehavior const original = pet.currentBehavior;
            pet.currentBehavior = requested; // temporary for selecting texture path
            loadPetTextures(pet);
            pet.currentBehavior = original; // preserve logical behavior for movement
            pet.animationTime = 0.0f;
            pet.currentFrame = 0;
        }
    }

    PetBehavior PetsBackground::deriveAnimationBehavior(Pet const& pet) const
    {
        float const speedAbs = std::abs(pet.velocity.x);
        if (speedAbs < 1.0f)
        {
            return PetBehavior::Idle;
        }
        // Use the pet's configured speeds to choose the closest locomotion animation
        float const walkMid = pet.walkSpeed * 0.75f;
        float const runMid = pet.runSpeed * 0.75f;
        float const fastMid = pet.runFastSpeed * 0.75f;
        if (speedAbs < walkMid)
            return PetBehavior::Walking;
        if (speedAbs < runMid)
            return PetBehavior::Running;
        if (speedAbs < fastMid)
            return PetBehavior::WalkingFast;
        return PetBehavior::WalkingFast;
    }

    PetBehavior PetsBackground::getAvailableAnimationFor(Pet const& pet, PetBehavior desired) const
    {
        // Normalize desired first
        PetBehavior normalized = desired;
        if (normalized == PetBehavior::WalkingFast)
            normalized = PetBehavior::Running;

        auto itType = assetsIndex.find(pet.petId);
        if (itType == assetsIndex.end())
            return normalized;
        auto itVar = itType->second.find(pet.colorVariant);
        if (itVar == itType->second.end())
            return normalized;
        auto const& have = itVar->second;
        auto has = [&](PetBehavior b)
        {
            return have.getCount(b) > 0;
        };

        if (has(normalized))
            return normalized;

        switch (normalized)
        {
            case PetBehavior::Lying:
                if (has(PetBehavior::Idle))
                    return PetBehavior::Idle;
                break;
            case PetBehavior::Climbing:
                if (has(PetBehavior::WallGrab))
                    return PetBehavior::WallGrab;
                if (has(PetBehavior::Idle))
                    return PetBehavior::Idle;
                break;
            case PetBehavior::WallGrab:
            case PetBehavior::Falling:
                if (has(PetBehavior::Idle))
                    return PetBehavior::Idle;
                break;
            case PetBehavior::Swipe:
                if (has(PetBehavior::Walking))
                    return PetBehavior::Walking;
                if (has(PetBehavior::Idle))
                    return PetBehavior::Idle;
                break;
            case PetBehavior::Running:
                if (has(PetBehavior::Walking))
                    return PetBehavior::Walking;
                if (has(PetBehavior::Idle))
                    return PetBehavior::Idle;
                break;
            case PetBehavior::Walking:
                if (has(PetBehavior::Idle))
                    return PetBehavior::Idle;
                break;
            case PetBehavior::ChangingDirection:
                if (has(PetBehavior::Walking))
                    return PetBehavior::Walking;
                if (has(PetBehavior::Idle))
                    return PetBehavior::Idle;
                break;
            default:
                break;
        }
        return PetBehavior::Idle;
    }

    // Utility helpers reintroduced (uniform size version)
    String PetsBackground::getRandomPetId()
    {
        if (discoveredPetIds.isEmpty())
            return String();
        // Try multiple times to pick a visible id
        for (int attempt = 0; attempt < 32; ++attempt)
        {
            int idx = (int)(floatDist(rng) * (float)discoveredPetIds.getCount());
            if (idx < 0)
                idx = 0;
            if (idx >= (int)discoveredPetIds.getCount())
                idx = (int)discoveredPetIds.getCount() - 1;
            if ((visiblePetsMask & (1u << idx)) != 0u)
            {
                return discoveredPetIds[(size_t)idx];
            }
        }
        // Fallback to first enabled id, else first id
        for (int i = 0; i < (int)discoveredPetIds.getCount(); ++i)
        {
            if ((visiblePetsMask & (1u << i)) != 0u)
                return discoveredPetIds[(size_t)i];
        }
        return discoveredPetIds[0];
    }

    Vector<String> PetsBackground::getAvailableColorVariants(String const& petId)
    {
        Vector<String> variants;
        auto itType = assetsIndex.find(petId);
        if (itType != assetsIndex.end())
        {
            for (auto const& [variant, behaviors] : itType->second)
            {
                bool hasIdle = behaviors.getCount(PetBehavior::Idle) > 0;
                bool hasWalk = behaviors.getCount(PetBehavior::Walking) > 0;
                bool hasRun = behaviors.getCount(PetBehavior::Running) > 0;
                bool hasSwipe = behaviors.getCount(PetBehavior::Swipe) > 0;
                if (hasIdle && hasWalk && hasRun && hasSwipe)
                {
                    variants.append(variant);
                }
            }
        }
        return variants;
    }

    String PetsBackground::getRandomColorVariant(String const& petId)
    {
        auto variants = getAvailableColorVariants(petId);
        if (variants.isEmpty())
        {
            return "";
        }
        int idx = static_cast<int>(floatDist(rng) * static_cast<float>(variants.getCount()));
        if (idx < 0)
            idx = 0;
        if (idx >= static_cast<int>(variants.getCount()))
            idx = static_cast<int>(variants.getCount()) - 1;
        return variants[static_cast<size_t>(idx)];
    }

    HashSet<String> PetsBackground::getActiveVariantsInUse(String const& petId) const
    {
        HashSet<String> used;
        for (auto const& p : pets)
        {
            if (p.petId == petId)
            {
                used.insert(p.colorVariant);
            }
        }
        return used;
    }

    String PetsBackground::getRandomColorVariantExcluding(String const& petId, HashSet<String> const& excludedVariants)
    {
        Vector<String> variants;
        auto itType = assetsIndex.find(petId);
        if (itType != assetsIndex.end())
        {
            for (auto const& kv : itType->second)
            {
                auto const& variant = kv.first;
                auto const& behaviors = kv.second;
                bool hasIdle = behaviors.getCount(PetBehavior::Idle) > 0;
                bool hasWalk = behaviors.getCount(PetBehavior::Walking) > 0;
                bool hasRun = behaviors.getCount(PetBehavior::Running) > 0;
                bool hasSwipe = behaviors.getCount(PetBehavior::Swipe) > 0;
                if (hasIdle && hasWalk && hasRun && hasSwipe && excludedVariants.getCount(variant) == 0)
                {
                    variants.append(variant);
                }
            }
        }

        if (variants.isEmpty())
            return "";
        int idx = static_cast<int>(floatDist(rng) * static_cast<float>(variants.getCount()));
        if (idx < 0)
            idx = 0;
        if (idx >= static_cast<int>(variants.getCount()))
            idx = static_cast<int>(variants.getCount()) - 1;
        return variants[(size_t)idx];
    }

    static String normalizeToken(String s)
    {
        if (s.isEmpty())
            return s;
        s[0] = (char)std::toupper((unsigned char)s[0]);
        for (size_t i = 1; i < s.getCount(); ++i)
            s[i] = (char)std::tolower((unsigned char)s[i]);
        return s;
    }

    String PetsBackground::toDisplayName(String const& id)
    {
        String name;
        name.reserve(id.getCount());
        // Replace separators with space and title-case
        String token;
        for (char c : id)
        {
            if (c == '-' || c == '_' || c == ' ')
            {
                if (!token.isEmpty())
                {
                    if (!name.isEmpty())
                        name += ' ';
                    name += normalizeToken(token);
                    token.removeAll();
                }
            }
            else
            {
                token += c;
            }
        }

        if (!token.isEmpty())
        {
            if (!name.isEmpty())
                name += ' ';
            name += normalizeToken(token);
        }
        return name;
    }

    void PetsBackground::discoverAvailablePets()
    {
        auto* extSvc = tryGetService<ExtensionService>();
        Path baseDir = extSvc ? Path(extSvc->getExtensionPath(MOSAIC_EXTENSION_NAME)) : Path();
        Path imagesDir = baseDir / "Images";
        discoveredPetIds.removeAll();
        petIdToDir.removeAll();
        petIdToDisplayName.removeAll();
        if (FileUtilities::exists(imagesDir) && FileUtilities::isDirectory(imagesDir))
        {
            for (auto const& dirPath : FileUtilities::listDirectories(imagesDir))
            {
                String id = dirPath.filename();
                discoveredPetIds.append(id);
            }
            std::sort(discoveredPetIds.begin(), discoveredPetIds.end());

            for (auto const& id : discoveredPetIds)
            {
                petIdToDir[id] = String("Images/") + id;
                petIdToDisplayName[id] = toDisplayName(id);
            }
        }
    }

    void PetsBackground::buildAssetIndex()
    {
        auto* extSvc = tryGetService<ExtensionService>();
        Path baseDir = extSvc ? Path(extSvc->getExtensionPath(MOSAIC_EXTENSION_NAME)) : Path();
        assetsIndex.removeAll();
        for (auto const& id : discoveredPetIds)
        {
            auto itDir = petIdToDir.find(id);
            if (itDir == petIdToDir.end())
                continue;
            String const& petDir = itDir->second;
            Path dir = baseDir / petDir;
            HashMap<String, HashSet<PetBehavior>> variants;
            if (FileUtilities::exists(dir))
            {
                for (auto const& filePath : FileUtilities::listFiles(dir))
                {
                    Path const path = filePath;

                    if (path.extension() != "gif")
                        continue;
                    String const filename = path.filename();
                    size_t const fpsPos = filename.findLast("_8fps.gif");

                    if (fpsPos == String::InvalidIndex)
                        continue;
                    size_t const us = filename.findLastOf('_', fpsPos - 1);

                    if (us == String::InvalidIndex)
                        continue;
                    String variant = filename.substring(0, us);
                    String suffix = filename.substring(us + 1, fpsPos - (us + 1));
                    PetBehavior behavior = PetBehavior::Idle;

                    if (suffix == "idle")
                        behavior = PetBehavior::Idle;
                    else if (suffix == "walk")
                        behavior = PetBehavior::Walking;
                    else if (suffix == "run")
                        behavior = PetBehavior::Running;
                    else if (suffix == "walk_fast")
                        behavior = PetBehavior::WalkingFast;
                    else if (suffix == "lie")
                        behavior = PetBehavior::Lying;
                    else if (suffix == "wallclimb")
                        behavior = PetBehavior::Climbing;
                    else if (suffix == "wallgrab")
                        behavior = PetBehavior::WallGrab;
                    else if (suffix == "fall_from_grab")
                        behavior = PetBehavior::Falling;
                    else if (suffix == "swipe")
                        behavior = PetBehavior::Swipe;
                    variants[variant].insert(behavior);
                }
            }
            // Filter to only variants with the required set
            HashMap<String, HashSet<PetBehavior>> filtered;

            for (auto& kv : variants)
            {
                auto const& beh = kv.second;
                if (beh.getCount(PetBehavior::Idle) && beh.getCount(PetBehavior::Walking) && beh.getCount(PetBehavior::Running) && beh.getCount(PetBehavior::Swipe))
                {
                    filtered.emplace(kv.first, kv.second);
                }
            }
            assetsIndex[id] = std::move(filtered);
        }

        // Remove any pet ids that have no valid variants
        Vector<String> filteredIds;
        filteredIds.reserve(discoveredPetIds.getCount());
        for (auto const& id : discoveredPetIds)
        {
            auto it = assetsIndex.find(id);
            if (it != assetsIndex.end() && !it->second.isEmpty())
            {
                filteredIds.append(id);
            }
        }
        discoveredPetIds.swap(filteredIds);
    }

    ImVec2 PetsBackground::getRandomSpawnPosition()
    {
        float targetHeight = settings.getTargetHeightPx();
        float refWidth = targetHeight; // approximate width before texture load; refined during render
        float xMax = std::max(0.0f, currentSize.x - refWidth);
        float x = floatDist(rng) * xMax;
        return ImVec2(x, 0.0f);
    }

    float PetsBackground::getBehaviorDuration(PetBehavior behavior)
    {
        switch (behavior)
        {
            case PetBehavior::Idle:
                return 2.0f + floatDist(rng) * 3.0f;
            case PetBehavior::Walking:
                return 4.0f + floatDist(rng) * 4.0f;
            case PetBehavior::Running:
                return 2.0f + floatDist(rng) * 2.0f;
            case PetBehavior::WalkingFast:
                return 1.0f + floatDist(rng) * 2.0f;
            case PetBehavior::ChangingDirection:
                return 0.5f;
            case PetBehavior::Swipe:
                return 1.0f;
            default:
                return 2.0f;
        }
    }

    float PetsBackground::getBehaviorSpeed(Pet const& pet, PetBehavior behavior)
    {
        // Scale speeds a bit with chosen size to keep motion perceptually similar
        float sizeScale = settings.getTargetHeightPx() / 64.0f; // 64px is new medium reference
        switch (behavior)
        {
            case PetBehavior::Idle:
                return 0.0f;
            case PetBehavior::Walking:
                return pet.walkSpeed * sizeScale;
            case PetBehavior::Running:
                return pet.runSpeed * sizeScale;
            case PetBehavior::WalkingFast:
                return pet.runFastSpeed * sizeScale;
            case PetBehavior::ChangingDirection:
                return (pet.walkSpeed * 0.5f) * sizeScale;
            case PetBehavior::Swipe:
                return 0.0f;
            default:
                return 0.0f;
        }
    }

    MOSAIC_REGISTER_TYPE_INFO(PetsBackgroundProvider)
}
