#include "CellularAutomataBackground.hpp"

#include "Mosaic/Core/Logging.hpp"

#include <algorithm>
#include <random>

namespace Mosaic
{
    MOSAIC_REGISTER_TYPE_INFO(CellularAutomataBackgroundProvider)
    bool CellularAutomataBackground::initialize()
    {
        MOSAIC_LOG_DEBUG("CellularAutomataBackground", "Initializing cellular automata effect");

        // Initialize random number generator
        std::random_device rd;
        rng.seed(rd());
        floatDist = std::uniform_real_distribution<float>(0.0f, 1.0f);

        return true;
    }

    void CellularAutomataBackground::finalize()
    {
        MOSAIC_LOG_DEBUG("CellularAutomataBackground", "Finalizing cellular automata effect");
        grid.removeAll();
        nextGrid.removeAll();
    }

    void CellularAutomataBackground::update(ImVec2 const& desiredSize)
    {
        float currentTime = static_cast<float>(ImGui::GetTime());
        float deltaTime = currentTime - lastUpdateTime;

        // Calculate optimal grid size based on desired size
        int newWidth = static_cast<int>(desiredSize.x / settings.cellSize);
        int newHeight = static_cast<int>(desiredSize.y / settings.cellSize);

        // Clamp grid size for performance
        newWidth = std::clamp(newWidth, 20, 200);
        newHeight = std::clamp(newHeight, 20, 150);

        if (currentSize.x != desiredSize.x || currentSize.y != desiredSize.y ||
            static_cast<int>(grid.getCount()) != newHeight ||
            (newHeight > 0 && static_cast<int>(grid[0].getCount()) != newWidth))
        {
            currentSize = desiredSize;
            resizeGrid(newWidth, newHeight);
            randomizeGrid();
            lastUpdateTime = currentTime;
            return;
        }

        // Update cellular automata simulation
        if (currentTime - lastUpdateTime >= settings.updateInterval)
        {
            updateCellularAutomata();
            lastUpdateTime = currentTime;
        }

        // Update visual effects
        updateVisualEffects(deltaTime);

        // Continuous spawning
        if (settings.continuousSpawn)
        {
            spawnTimer += deltaTime;
            if (spawnTimer >= 1.0f)  // Check every second
            {
                spawnRandomCells();
                spawnTimer = 0.0f;

                // Occasionally add interesting patterns
                if (generation % 100 == 0 && floatDist(rng) < 0.3f)
                {
                    addRandomPattern();
                }
            }
        }
    }

    void CellularAutomataBackground::render(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        if (grid.isEmpty())
        {
            return;
        }

        drawGrid(drawList, origin, size);
    }

    void CellularAutomataBackground::resizeGrid(int width, int height)
    {
        settings.gridWidth = width;
        settings.gridHeight = height;

        grid.resize(height);
        nextGrid.resize(height);

        for (int y = 0; y < height; ++y)
        {
            grid[y].resize(width);
            nextGrid[y].resize(width);
        }

        MOSAIC_LOG_DEBUG("CellularAutomataBackground", "Grid resized to {}x{}", width, height);
    }

    void CellularAutomataBackground::randomizeGrid()
    {
        for (int y = 0; y < settings.gridHeight; ++y)
        {
            for (int x = 0; x < settings.gridWidth; ++x)
            {
                if (floatDist(rng) < settings.spawnProbability)
                {
                    grid[y][x].state = CellState::Alive;
                    grid[y][x].life = 1.0f;
                    grid[y][x].age = 0;
                }
                else
                {
                    grid[y][x].state = CellState::Dead;
                    grid[y][x].life = 0.0f;
                    grid[y][x].age = 0;
                }
                grid[y][x].changed = false;
            }
        }

        generation = 0;
        MOSAIC_LOG_DEBUG("CellularAutomataBackground", "Grid randomized with {} probability", settings.spawnProbability);
    }

    void CellularAutomataBackground::updateCellularAutomata()
    {
        // Copy current grid to next grid
        for (int y = 0; y < settings.gridHeight; ++y)
        {
            for (int x = 0; x < settings.gridWidth; ++x)
            {
                nextGrid[y][x] = grid[y][x];
                nextGrid[y][x].changed = false;
            }
        }

        // Apply cellular automata rules
        for (int y = 0; y < settings.gridHeight; ++y)
        {
            for (int x = 0; x < settings.gridWidth; ++x)
            {
                int liveNeighbors = countLiveNeighbors(x, y);
                bool shouldLive = shouldCellLive(x, y, liveNeighbors);
                bool currentlyAlive = (grid[y][x].state == CellState::Alive);

                if (shouldLive && !currentlyAlive)
                {
                    // Birth
                    nextGrid[y][x].state = CellState::Alive;
                    nextGrid[y][x].life = 1.0f;
                    nextGrid[y][x].age = 0;
                    nextGrid[y][x].changed = true;
                }
                else if (!shouldLive && currentlyAlive)
                {
                    // Death
                    nextGrid[y][x].state = CellState::Dying;
                    nextGrid[y][x].changed = true;
                }
                else if (currentlyAlive)
                {
                    // Survival - age the cell
                    nextGrid[y][x].age++;
                }
            }
        }

        // Swap grids
        std::swap(grid, nextGrid);
        generation++;
    }

    void CellularAutomataBackground::updateVisualEffects(float deltaTime)
    {
        for (int y = 0; y < settings.gridHeight; ++y)
        {
            for (int x = 0; x < settings.gridWidth; ++x)
            {
                Cell& cell = grid[y][x];

                if (cell.state == CellState::Dying)
                {
                    // Fade out dying cells
                    cell.life -= settings.fadeSpeed * deltaTime;

                    if (cell.life <= 0.0f)
                    {
                        cell.state = CellState::Dead;
                        cell.life = 0.0f;
                        cell.age = 0;
                    }
                }
                else if (cell.state == CellState::Dead && settings.showTrails)
                {
                    // Fade out dead cells slowly for trail effect
                    cell.life -= settings.fadeSpeed * 0.1f * deltaTime;
                    cell.life = std::max(0.0f, cell.life);
                }
            }
        }
    }

    int CellularAutomataBackground::countLiveNeighbors(int x, int y) const
    {
        int count = 0;

        for (int dy = -1; dy <= 1; ++dy)
        {
            for (int dx = -1; dx <= 1; ++dx)
            {
                if (dx == 0 && dy == 0)
                    continue;  // Skip center cell

                int nx = x + dx;
                int ny = y + dy;

                // Wrap around edges for toroidal topology
                nx = (nx + settings.gridWidth) % settings.gridWidth;
                ny = (ny + settings.gridHeight) % settings.gridHeight;

                if (grid[ny][nx].state == CellState::Alive)
                {
                    count++;
                }
            }
        }

        return count;
    }

    bool CellularAutomataBackground::shouldCellLive(int x, int y, int liveNeighbors) const
    {
        bool currentlyAlive = (grid[y][x].state == CellState::Alive);

        if (currentlyAlive)
        {
            // Check survival rules
            return std::find(settings.survivalRules.begin(), settings.survivalRules.end(), liveNeighbors) != settings.survivalRules.end();
        }
        else
        {
            // Check birth rules
            return std::find(settings.birthRules.begin(), settings.birthRules.end(), liveNeighbors) != settings.birthRules.end();
        }
    }

    void CellularAutomataBackground::spawnRandomCells()
    {
        int spawnCount = static_cast<int>(settings.gridWidth * settings.gridHeight * settings.spawnRate);

        for (int i = 0; i < spawnCount; ++i)
        {
            int x = static_cast<int>(floatDist(rng) * settings.gridWidth);
            int y = static_cast<int>(floatDist(rng) * settings.gridHeight);

            if (grid[y][x].state == CellState::Dead)
            {
                grid[y][x].state = CellState::Alive;
                grid[y][x].life = 1.0f;
                grid[y][x].age = 0;
            }
        }
    }

    ImU32 CellularAutomataBackground::getCellColor(Cell const& cell) const
    {
        if (cell.state == CellState::Dead && cell.life <= 0.0f)
        {
            return settings.deadColor;
        }

        ImU32 baseColor;
        if (cell.state == CellState::Alive)
        {
            baseColor = settings.aliveColor;

            if (settings.colorByAge)
            {
                // Color shift based on age
                float ageFactor = std::min(1.0f, cell.age / 20.0f);
                int r = (baseColor >> 0) & 0xFF;
                int g = (baseColor >> 8) & 0xFF;
                int b = (baseColor >> 16) & 0xFF;
                int a = (baseColor >> 24) & 0xFF;

                // Shift towards blue/purple with age
                r = static_cast<int>(r * (1.0f - ageFactor * 0.5f));
                b = std::min(255, static_cast<int>(b + ageFactor * 100));

                baseColor = IM_COL32(r, g, b, a);
            }
        }
        else if (cell.state == CellState::Dying)
        {
            baseColor = settings.dyingColor;
        }
        else
        {
            baseColor = settings.deadColor;
        }

        // Apply life/fade factor
        int r = (baseColor >> 0) & 0xFF;
        int g = (baseColor >> 8) & 0xFF;
        int b = (baseColor >> 16) & 0xFF;
        int a = (baseColor >> 24) & 0xFF;

        float alphaMod = cell.life;
        a = static_cast<int>(a * alphaMod);

        return IM_COL32(r, g, b, a);
    }

    void CellularAutomataBackground::drawGrid(ImDrawList* drawList, ImVec2 const& origin, ImVec2 const& size)
    {
        float cellWidth = size.x / settings.gridWidth;
        float cellHeight = size.y / settings.gridHeight;

        for (int y = 0; y < settings.gridHeight; ++y)
        {
            for (int x = 0; x < settings.gridWidth; ++x)
            {
                Cell const& cell = grid[y][x];

                if (cell.life > 0.0f)
                {
                    ImVec2 pos1(origin.x + x * cellWidth, origin.y + y * cellHeight);
                    ImVec2 pos2(pos1.x + cellWidth, pos1.y + cellHeight);

                    ImU32 color = getCellColor(cell);
                    drawList->AddRectFilled(pos1, pos2, color);

                    // Add subtle glow for alive cells
                    if (cell.state == CellState::Alive)
                    {
                        ImU32 glowColor = IM_COL32(255, 255, 255, static_cast<int>(30 * cell.life));
                        drawList->AddRect(pos1, pos2, glowColor);
                    }
                }
            }
        }
    }

    void CellularAutomataBackground::loadGliderPattern(int centerX, int centerY)
    {
        // Classic glider pattern
        Vector<std::pair<int, int>> pattern = {
            {1, 0}, {2, 1}, {0, 2}, {1, 2}, {2, 2}};

        for (auto const& [dx, dy] : pattern)
        {
            int x = centerX + dx - 1;
            int y = centerY + dy - 1;

            if (x >= 0 && x < settings.gridWidth && y >= 0 && y < settings.gridHeight)
            {
                grid[y][x].state = CellState::Alive;
                grid[y][x].life = 1.0f;
                grid[y][x].age = 0;
            }
        }
    }

    void CellularAutomataBackground::loadPulsarPattern(int centerX, int centerY)
    {
        // Pulsar pattern (period 3 oscillator)
        Vector<std::pair<int, int>> pattern = {
            {-6, -4}, {-6, -3}, {-6, -2}, {-6, 2}, {-6, 3}, {-6, 4}, {-4, -6}, {-3, -6}, {-2, -6}, {2, -6}, {3, -6}, {4, -6}, {-4, -1}, {-3, -1}, {-2, -1}, {2, -1}, {3, -1}, {4, -1}, {-4, 1}, {-3, 1}, {-2, 1}, {2, 1}, {3, 1}, {4, 1}, {-4, 6}, {-3, 6}, {-2, 6}, {2, 6}, {3, 6}, {4, 6}, {6, -4}, {6, -3}, {6, -2}, {6, 2}, {6, 3}, {6, 4}, {1, -4}, {1, -3}, {1, -2}, {1, 2}, {1, 3}, {1, 4}, {-1, -4}, {-1, -3}, {-1, -2}, {-1, 2}, {-1, 3}, {-1, 4}};

        for (auto const& [dx, dy] : pattern)
        {
            int x = centerX + dx;
            int y = centerY + dy;

            if (x >= 0 && x < settings.gridWidth && y >= 0 && y < settings.gridHeight)
            {
                grid[y][x].state = CellState::Alive;
                grid[y][x].life = 1.0f;
                grid[y][x].age = 0;
            }
        }
    }

    void CellularAutomataBackground::addRandomPattern()
    {
        int centerX = static_cast<int>(floatDist(rng) * settings.gridWidth);
        int centerY = static_cast<int>(floatDist(rng) * settings.gridHeight);

        float patternChoice = floatDist(rng);

        if (patternChoice < 0.4f)
        {
            loadGliderPattern(centerX, centerY);
        }
        else if (patternChoice < 0.7f && settings.gridWidth > 20 && settings.gridHeight > 20)
        {
            loadPulsarPattern(centerX, centerY);
        }
        else
        {
            // Random cluster
            for (int dy = -2; dy <= 2; ++dy)
            {
                for (int dx = -2; dx <= 2; ++dx)
                {
                    if (floatDist(rng) < 0.6f)
                    {
                        int x = centerX + dx;
                        int y = centerY + dy;

                        if (x >= 0 && x < settings.gridWidth && y >= 0 && y < settings.gridHeight)
                        {
                            grid[y][x].state = CellState::Alive;
                            grid[y][x].life = 1.0f;
                            grid[y][x].age = 0;
                        }
                    }
                }
            }
        }
    }
}
