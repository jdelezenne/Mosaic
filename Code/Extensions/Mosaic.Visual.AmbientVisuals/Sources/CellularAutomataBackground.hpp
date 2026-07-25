#pragma once

#include "AmbientVisualProvider.hpp"

#include "Mosaic/Core/Foundation.hpp"

#include <random>

namespace Mosaic
{
    /// Cellular Automata background effect
    /// Implements Conway's Game of Life and other rule-based pattern evolution
    class CellularAutomataBackground final : public AmbientVisual
    {
    public:
        CellularAutomataBackground() = default;
        ~CellularAutomataBackground() override = default;

        // AmbientVisual implementation
        bool initialize() override;
        void finalize() override;
        void update(ImVec2 const& desiredSize) override;
        void render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size) override;

    private:
        struct Settings
        {
            int gridWidth = 120;
            int gridHeight = 80;
            float cellSize = 4.0f;
            float updateInterval = 0.1f;    // Seconds between generations
            float spawnProbability = 0.15f; // Initial cell spawn chance
            bool continuousSpawn = true;    // Keep spawning new cells
            float spawnRate = 0.001f;       // Continuous spawn rate per cell per frame

            // Visual settings
            ImU32 aliveColor = IM_COL32(0, 255, 120, 255);
            ImU32 dyingColor = IM_COL32(255, 100, 0, 180);
            ImU32 deadColor = IM_COL32(20, 20, 40, 60);
            float fadeSpeed = 3.0f;
            bool showTrails = true;
            bool colorByAge = true;

            // Rules (Conway's Game of Life by default)
            Vector<int> birthRules = {3};       // Neighbors needed for birth
            Vector<int> survivalRules = {2, 3}; // Neighbors needed for survival
        };

        enum class CellState
        {
            Dead = 0,
            Alive = 1,
            Dying = 2
        };

        struct Cell
        {
            CellState state = CellState::Dead;
            float life = 0.0f;    // Life/fade value [0, 1]
            int age = 0;          // Age in generations
            bool changed = false; // Updated this frame
        };

        Settings settings;
        ImVec2 currentSize;
        float lastUpdateTime = 0.0f;
        float spawnTimer = 0.0f;
        int generation = 0;

        // Grid data
        Vector<Vector<Cell>> grid;
        Vector<Vector<Cell>> nextGrid;
        std::mt19937 rng;
        std::uniform_real_distribution<float> floatDist;

        void resizeGrid(int width, int height);
        void randomizeGrid();
        void updateCellularAutomata();
        void updateVisualEffects(float deltaTime);
        int countLiveNeighbors(int x, int y) const;
        bool shouldCellLive(int x, int y, int liveNeighbors) const;
        void spawnRandomCells();

        ImU32 getCellColor(Cell const& cell) const;
        void drawGrid(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size);

        // Preset patterns
        void loadGliderPattern(int centerX, int centerY);
        void loadPulsarPattern(int centerX, int centerY);
        void loadGosperGliderGunPattern(int centerX, int centerY);
        void addRandomPattern();
    };

    /// Provider for Cellular Automata workspace effect
    class CellularAutomataBackgroundProvider final : public AmbientVisualProvider
    {
        MOSAIC_DERIVED_TYPE_INFO(CellularAutomataBackgroundProvider, AmbientVisualProvider)
        MOSAIC_TYPE_DISPLAY_NAME("Cellular Automata")

    public:
        CellularAutomataBackgroundProvider() = default;
        ~CellularAutomataBackgroundProvider() override = default;

        std::unique_ptr<AmbientVisual> createEffect() override
        {
            return std::make_unique<CellularAutomataBackground>();
        }
    };
}
