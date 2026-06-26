#include "FlowingBackground.hpp"
#include "AmbientVisualService.hpp"

#include "Mosaic/UI/ThemeManager.hpp"

#include <random>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(FlowingBackgroundProvider)
    bool FlowingBackground::initialize()
    {
        // Initialize particles
        particles.resize(50);

        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_real_distribution<> dis(0.0, 1.0);

        for (auto& particle : particles)
        {
            particle.position = ImVec2(dis(gen) * 1920.0f, dis(gen) * 1080.0f);
            particle.velocity = ImVec2((dis(gen) - 0.5f) * 20.0f, (dis(gen) - 0.5f) * 20.0f);
            particle.life = dis(gen);
            particle.size = 2.0f + dis(gen) * 4.0f;
        }

        return true;
    }

    void FlowingBackground::finalize()
    {
        particles.removeAll();
    }

    void FlowingBackground::update(ImVec2 const& desiredSize)
    {
        double const now = ImGui::GetTime();
        if (lastUpdateTime == 0.0)
        {
            lastUpdateTime = now;
        }

        double const deltaTime = now - lastUpdateTime;
        animationTime += static_cast<float>(deltaTime * 2.5); // 2.5x speed multiplier
        lastUpdateTime = now;

        // Update particles
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_real_distribution<> dis(0.0, 1.0);

        for (auto& particle : particles)
        {
            particle.position.x += particle.velocity.x * deltaTime;
            particle.position.y += particle.velocity.y * deltaTime;
            particle.life -= deltaTime * 0.2f;

            // Respawn particles that die or go off screen
            if (particle.life <= 0.0f ||
                particle.position.x < -50 || particle.position.x > desiredSize.x + 50 ||
                particle.position.y < -50 || particle.position.y > desiredSize.y + 50)
            {
                particle.position = ImVec2(dis(gen) * desiredSize.x, dis(gen) * desiredSize.y);
                particle.velocity = ImVec2((dis(gen) - 0.5f) * 30.0f, (dis(gen) - 0.5f) * 30.0f);
                particle.life = 1.0f;
                particle.size = 1.0f + dis(gen) * 3.0f;
            }
        }
    }

    void FlowingBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        ImVec4 accentColor = Theme::Accent();

        for (const auto& particle : particles)
        {
            float alpha = particle.life * 0.6f;
            ImU32 color = ImGui::ColorConvertFloat4ToU32(ImVec4(accentColor.x, accentColor.y, accentColor.z, alpha));

            ImVec2 screenPos = ImVec2(origin.x + particle.position.x, origin.y + particle.position.y);
            drawList->AddCircleFilled(screenPos, particle.size, color, 16);
        }
    }
}
