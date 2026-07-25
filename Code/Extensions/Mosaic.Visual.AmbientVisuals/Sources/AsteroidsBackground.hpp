#pragma once

#include "AmbientVisualProvider.hpp"

#include "Mosaic/Core/Foundation.hpp"

#include <random>

namespace Mosaic
{
    class AsteroidsBackground : public AmbientVisual
    {
    private:
        // OpenGL resources
        unsigned int glProgram = 0;
        unsigned int glVao = 0;
        unsigned int glVbo = 0;
        unsigned int glFbo = 0;
        unsigned int glTextureId = 0;
        int rtWidth = 0;
        int rtHeight = 0;

        // Game constants
        static constexpr int MAX_ASTEROIDS = 20;
        static constexpr int MAX_BULLETS = 10;
        static constexpr int MAX_PARTICLES = 100;

        // Game objects
        struct Spaceship
        {
            float x = 0.0f;
            float y = 0.0f;
            float angle = 0.0f;
            float velocityX = 0.0f;
            float velocityY = 0.0f;
            float size = 12.0f;
            bool thrusting = false;
            float thrustTime = 0.0f;
            float nextShootTime = 0.0f;
            float turnDirection = 0.0f; // -1, 0, or 1
            bool alive = true;
            float respawnTime = 0.0f;
        } spaceship;

        struct Asteroid
        {
            float x = 0.0f;
            float y = 0.0f;
            float velocityX = 0.0f;
            float velocityY = 0.0f;
            float angle = 0.0f;
            float angularVelocity = 0.0f;
            float size = 0.0f; // 0 = inactive, 1 = small, 2 = medium, 3 = large
            bool active = false;
        };
        Vector<Asteroid> asteroids;

        struct Bullet
        {
            float x = 0.0f;
            float y = 0.0f;
            float velocityX = 0.0f;
            float velocityY = 0.0f;
            float life = 0.0f;
            bool active = false;
        };
        Vector<Bullet> bullets;

        struct Particle
        {
            float x = 0.0f;
            float y = 0.0f;
            float velocityX = 0.0f;
            float velocityY = 0.0f;
            float life = 0.0f;
            float maxLife = 0.0f;
            bool active = false;
        };
        Vector<Particle> particles;

        // Game state
        std::mt19937 rng{std::random_device{}()};
        float animationTime = 0.0f;
        double lastUpdateTime = 0.0;
        bool gameStarted = false;
        int score = 0;

        // AI state
        float aiChangeDirectionTime = 0.0f;
        float aiAvoidanceAngle = 0.0f;
        bool aiAvoiding = false;

    public:
        AsteroidsBackground() = default;
        ~AsteroidsBackground() override = default;

        bool initialize() override;
        void finalize() override;

        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        void ensureResources(ImVec2 const& desiredSize);
        void updateGameLogic(float deltaTime, ImVec2 const& size);
        void renderToTexture();

        void initializeGame(ImVec2 const& size);

        void spawnAsteroid(float x, float y, int size, float velocityX = 0.0f, float velocityY = 0.0f);
        void shootBullet();

        void createExplosion(float x, float y, int intensity);

        void updateSpaceship(float deltaTime, ImVec2 const& size);
        void updateAsteroids(float deltaTime, ImVec2 const& size);
        void updateBullets(float deltaTime, ImVec2 const& size);
        void updateParticles(float deltaTime);

        void checkCollisions(ImVec2 const& size);

        static void wrapPosition(float& x, float& y, ImVec2 const& size);
        static float distanceSquared(float x1, float y1, float x2, float y2);
    };

    class AsteroidsBackgroundProvider final : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(AsteroidsBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Asteroids")

    public:
        AsteroidsBackgroundProvider() = default;
        ~AsteroidsBackgroundProvider() override = default;

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<AsteroidsBackground>();
        }
    };
}
