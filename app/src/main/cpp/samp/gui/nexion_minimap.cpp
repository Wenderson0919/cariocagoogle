#include "nexion_minimap.h"
#include "RadarLayout.h"
#include "LeituraRgba.h"
#include "IconesRadar.h"
#include <atomic>
#include "ControleChatImperio.h"
#include <cfloat>
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <mutex>

#include "../main.h"
#include "../java/jniutil.h"
#include "../game/game.h"
#include "../game/playerped.h"
#include "../game/vehicle.h"
#include "../game/Entity/Placeable.h"
#include "../game/Entity/CPhysical.h"
#include "../game/Camera.h"
#include "../game/RW/RenderWare.h"
#include "../vendor/imgui/imgui.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <limits>
#include <memory>
#include <queue>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

extern CGame* pGame;
extern CJavaWrapper* pJavaWrapper;

namespace
{
    std::mutex g_assetsMutex;
    jobject g_assetsGlobal = nullptr;
    imperio::IconesRadar g_imperioPontos;
    AAssetManager* g_assetsManager = nullptr;

    constexpr float kPi = 3.14159265358979323846f;
    constexpr float kWorldHalf = 3000.0f;
    constexpr float kWorldSize = kWorldHalf * 2.0f;
    constexpr float kOnFootRange = 190.0f;
    constexpr float kVehicleRange = 320.0f;
    float g_miniMapBlipVisibilityRange = 480.0f;

    constexpr float kRouteDeviationDistance = 45.0f;
    constexpr uint32_t kRouteRecalculationCooldownMs = 1500;
    constexpr float kDestinationArrivalDistance = 18.0f;

    constexpr int kMapWidth = 1024;
    constexpr int kMapHeight = 1024;
    constexpr int kDestinationMarkerWidth = 43;
    constexpr int kDestinationMarkerHeight = 43;
    constexpr int kServerBlipIconWidth = 32;
    constexpr int kServerBlipIconHeight = 32;
    constexpr size_t kMapBytesPerPixel = 4;
    constexpr size_t kServerBlipCount = 100;
    constexpr size_t kServerBlipTextureCount = 195;

    // Grid GPS 256x256 gerado a partir das estradas do mapa customizado (imperio_radar/gps_grid.bin).
    // Valores: 1 = estrada/ponte, 12 = terreno, 255 = oceano bloqueado.
    constexpr int kGpsGridSize = 256;
    constexpr size_t kGpsGridBytes = static_cast<size_t>(kGpsGridSize * kGpsGridSize);
    constexpr uint8_t kGpsBlockedCell = 255;

    // Cor do oceano do mapa customizado para preencher toda a tela sem bordas.
    constexpr ImU32 kOceanColor = IM_COL32(69, 144, 240, 255);
    // Cor da linha da rota GPS (laranja vibrante com contorno escuro, igual ao vídeo).
    constexpr ImU32 kRouteOutlineColor = IM_COL32(10, 12, 16, 210);
    constexpr ImU32 kRouteLineColor = IM_COL32(255, 130, 28, 255);

    struct ServerBlip
    {
        bool active = false;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        uint8_t type = 0;
        uint32_t color = 0xFFFFFFFF;
        uint8_t style = 0;
    };

    struct WorldPoint
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    struct RouteProjection
    {
        size_t segment = 0;
        float segmentProjection = 0.0f;
        float distanceSquared = std::numeric_limits<float>::infinity();
    };

    std::array<ServerBlip, kServerBlipCount> g_serverBlips{};
    RwTexture* g_mapTexture = nullptr;
    RwTexture* g_destinationMarkerTexture = nullptr;
    std::array<RwTexture*, kServerBlipTextureCount> g_serverBlipTextures{};
    std::array<uint32_t, kServerBlipTextureCount> g_nextServerBlipTextureLoadAttempt{};
    uint32_t g_nextTextureLoadAttempt = 0;
    uint32_t g_nextDestinationMarkerLoadAttempt = 0;

    bool g_largeMapOpen = false;
    bool g_largeMapDragging = false;
    bool g_miniMapTouchActive = false;
    ImVec2 g_largeMapLastTouch(0.0f, 0.0f);
    ImVec2 g_largeMapCenterUv(0.5f, 0.65f);
    ImVec2 g_lastDisplaySize(0.0f, 0.0f);
    float g_largeMapZoom = 1.0f;

    constexpr int kLargeMapTouchCount = 3;
    std::array<ImVec2, kLargeMapTouchCount> g_largeMapTouchPosition{};
    std::array<ImVec2, kLargeMapTouchCount> g_largeMapTouchStart{};
    std::array<bool, kLargeMapTouchCount> g_largeMapTouchDown{};
    std::array<bool, kLargeMapTouchCount> g_largeMapTouchMoved{};
    bool g_largeMapPinching = false;
    float g_largeMapPinchDistance = 0.0f;
    bool g_ignoreMapOpenTouchRelease = false;

    bool g_destinationActive = false;
    ImVec2 g_destinationUv(0.5f, 0.65f);

    std::shared_ptr<const std::vector<uint8_t>> g_gpsGrid;
    std::vector<WorldPoint> g_roadRoute;
    bool g_gpsGridLoading = false;
    bool g_routeCalculating = false;
    uint32_t g_nextGpsGridLoadAttempt = 0;
    uint32_t g_routeGeneration = 0;
    uint32_t g_nextRouteRecalculationTick = 0;
    size_t g_routeProgressSegment = 0;

    bool g_miniMapMotionInitialized = false;
    float g_smoothedMiniMapHeading = 0.0f;
    float g_smoothedMiniMapWorldRange = kOnFootRange;
    uint32_t g_lastMiniMapMotionTick = 0;

    CPlaceable* GetRadarSubject(CPlayerPed* playerPed, bool& inVehicle);
    void StartRoadRouteCalculationForDestination();

    void SetLargeMapOpenState(bool open)
    {
        if (g_largeMapOpen == open) return;
        g_largeMapOpen = open;
        if (pJavaWrapper) pJavaWrapper->SetNexionHudLogoVisible(!open);
    }

    float DistanceSquared(float ax, float ay, float bx, float by)
    {
        const float dx = ax - bx;
        const float dy = ay - by;
        return dx * dx + dy * dy;
    }

    void WorldToGrid(float worldX, float worldY, int& gx, int& gy)
    {
        const float uvX = std::clamp((worldX + kWorldHalf) / kWorldSize, 0.0f, 0.9999f);
        const float uvY = std::clamp((kWorldHalf - worldY) / kWorldSize, 0.0f, 0.9999f);
        gx = std::clamp(static_cast<int>(uvX * kGpsGridSize), 0, kGpsGridSize - 1);
        gy = std::clamp(static_cast<int>(uvY * kGpsGridSize), 0, kGpsGridSize - 1);
    }

    WorldPoint GridToWorld(int gx, int gy)
    {
        const float uvX = (static_cast<float>(gx) + 0.5f) / static_cast<float>(kGpsGridSize);
        const float uvY = (static_cast<float>(gy) + 0.5f) / static_cast<float>(kGpsGridSize);
        return { uvX * kWorldSize - kWorldHalf, kWorldHalf - uvY * kWorldSize };
    }

    void FindNearestPassableCell(const std::vector<uint8_t>& grid, int& gx, int& gy)
    {
        if (grid[static_cast<size_t>(gy * kGpsGridSize + gx)] != kGpsBlockedCell) return;
        for (int radius = 1; radius <= 24; ++radius)
        {
            for (int dy = -radius; dy <= radius; ++dy)
            {
                for (int dx = -radius; dx <= radius; ++dx)
                {
                    if (std::abs(dx) != radius && std::abs(dy) != radius) continue;
                    const int nx = gx + dx;
                    const int ny = gy + dy;
                    if (nx < 0 || ny < 0 || nx >= kGpsGridSize || ny >= kGpsGridSize) continue;
                    if (grid[static_cast<size_t>(ny * kGpsGridSize + nx)] != kGpsBlockedCell)
                    {
                        gx = nx;
                        gy = ny;
                        return;
                    }
                }
            }
        }
    }

    std::vector<WorldPoint> ComputeGridRoute(const std::vector<uint8_t>& grid,
                                             float startX, float startY,
                                             float targetX, float targetY)
    {
        if (grid.size() != kGpsGridBytes)
            return { { startX, startY }, { targetX, targetY } };

        int sx = 0, sy = 0, tx = 0, ty = 0;
        WorldToGrid(startX, startY, sx, sy);
        WorldToGrid(targetX, targetY, tx, ty);
        FindNearestPassableCell(grid, sx, sy);
        FindNearestPassableCell(grid, tx, ty);

        const int startIdx = sy * kGpsGridSize + sx;
        const int targetIdx = ty * kGpsGridSize + tx;
        if (startIdx == targetIdx)
            return { { startX, startY }, { targetX, targetY } };

        std::vector<float> gScore(kGpsGridBytes, std::numeric_limits<float>::infinity());
        std::vector<int> cameFrom(kGpsGridBytes, -1);
        std::vector<uint8_t> closed(kGpsGridBytes, 0);

        using Node = std::pair<float, int>;
        std::priority_queue<Node, std::vector<Node>, std::greater<Node>> open;

        auto heuristic = [&](int idx) -> float {
            const int x = idx % kGpsGridSize;
            const int y = idx / kGpsGridSize;
            const float dx = static_cast<float>(tx - x);
            const float dy = static_cast<float>(ty - y);
            return std::sqrt(dx * dx + dy * dy);
        };

        gScore[static_cast<size_t>(startIdx)] = 0.0f;
        open.emplace(heuristic(startIdx), startIdx);

        static constexpr int kDx[8] = { -1, 1, 0, 0, -1, 1, -1, 1 };
        static constexpr int kDy[8] = { 0, 0, -1, 1, -1, -1, 1, 1 };
        static constexpr float kStep[8] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.4142135f, 1.4142135f, 1.4142135f, 1.4142135f };

        bool found = false;
        while (!open.empty())
        {
            const int current = open.top().second;
            open.pop();
            if (closed[static_cast<size_t>(current)]) continue;
            closed[static_cast<size_t>(current)] = 1;

            if (current == targetIdx)
            {
                found = true;
                break;
            }

            const int cx = current % kGpsGridSize;
            const int cy = current / kGpsGridSize;
            const float curG = gScore[static_cast<size_t>(current)];

            for (int d = 0; d < 8; ++d)
            {
                const int nx = cx + kDx[d];
                const int ny = cy + kDy[d];
                if (nx < 0 || ny < 0 || nx >= kGpsGridSize || ny >= kGpsGridSize) continue;
                const int nIdx = ny * kGpsGridSize + nx;
                if (closed[static_cast<size_t>(nIdx)]) continue;
                const uint8_t cellCost = grid[static_cast<size_t>(nIdx)];
                if (cellCost == kGpsBlockedCell) continue;

                const float tentativeG = curG + kStep[d] * static_cast<float>(cellCost);
                if (tentativeG < gScore[static_cast<size_t>(nIdx)])
                {
                    gScore[static_cast<size_t>(nIdx)] = tentativeG;
                    cameFrom[static_cast<size_t>(nIdx)] = current;
                    open.emplace(tentativeG + heuristic(nIdx), nIdx);
                }
            }
        }

        if (!found)
            return { { startX, startY }, { targetX, targetY } };

        std::vector<int> reverseCells;
        reverseCells.reserve(512);
        for (int cur = targetIdx; cur >= 0; cur = cameFrom[static_cast<size_t>(cur)])
        {
            reverseCells.push_back(cur);
            if (cur == startIdx) break;
        }

        std::vector<WorldPoint> route;
        route.reserve(reverseCells.size() + 2);
        route.push_back({ startX, startY });

        // Compacta pontos colineares para deixar a linha mais limpa e leve.
        int prevDirX = 99;
        int prevDirY = 99;
        for (size_t i = reverseCells.size(); i-- > 0;)
        {
            const int idx = reverseCells[i];
            const int x = idx % kGpsGridSize;
            const int y = idx / kGpsGridSize;
            if (i > 0 && i + 1 < reverseCells.size())
            {
                const int nextIdx = reverseCells[i - 1];
                const int dx = (nextIdx % kGpsGridSize) - x;
                const int dy = (nextIdx / kGpsGridSize) - y;
                if (dx == prevDirX && dy == prevDirY) continue;
                prevDirX = dx;
                prevDirY = dy;
            }
            route.push_back(GridToWorld(x, y));
        }
        route.push_back({ targetX, targetY });
        return route;
    }

    void EnsureGpsGridLoaded()
    {
        if (g_gpsGrid || g_gpsGridLoading) return;
        const uint32_t now = GetTickCount();
        if (now < g_nextGpsGridLoadAttempt) return;
        g_nextGpsGridLoadAttempt = now + 5000;

        std::vector<uint8_t> loaded(kGpsGridBytes);
        bool ok = false;
        {
            std::lock_guard<std::mutex> lock(g_assetsMutex);
            AAsset* asset = g_assetsManager ? AAssetManager_open(g_assetsManager, "imperio_radar/gps_grid.bin", AASSET_MODE_BUFFER) : nullptr;
            if (asset)
            {
                if (AAsset_getLength64(asset) == static_cast<off64_t>(kGpsGridBytes))
                {
                    size_t total = 0;
                    while (total < kGpsGridBytes)
                    {
                        const int r = AAsset_read(asset, loaded.data() + total, kGpsGridBytes - total);
                        if (r <= 0) break;
                        total += static_cast<size_t>(r);
                    }
                    ok = (total == kGpsGridBytes);
                }
                AAsset_close(asset);
            }
        }
        if (ok)
        {
            g_gpsGrid = std::make_shared<const std::vector<uint8_t>>(std::move(loaded));
            FLog("NexionMiniMap: malha GPS customizada carregada (256x256)");
            if (g_destinationActive)
                StartRoadRouteCalculationForDestination();
        }
    }

    void StartRoadRouteCalculationForDestination()
    {
        if (!g_destinationActive || !pGame) return;

        CPlayerPed* playerPed = pGame->FindPlayerPed();
        bool inVehicle = false;
        CPlaceable* subject = GetRadarSubject(playerPed, inVehicle);
        if (!subject) return;

        const CVector& position = subject->GetPosition();
        const float targetX = g_destinationUv.x * kWorldSize - kWorldHalf;
        const float targetY = kWorldHalf - g_destinationUv.y * kWorldSize;

        if (!g_gpsGrid)
        {
            g_roadRoute = { { position.x, position.y }, { targetX, targetY } };
            g_routeProgressSegment = 0;
            return;
        }

        const uint32_t requestGeneration = ++g_routeGeneration;
        g_nextRouteRecalculationTick = GetTickCount() + kRouteRecalculationCooldownMs;
        const std::shared_ptr<const std::vector<uint8_t>> grid = g_gpsGrid;
        g_routeCalculating = true;

        std::thread([grid, requestGeneration, startX = position.x, startY = position.y, targetX, targetY]() {
            std::vector<WorldPoint> route = ComputeGridRoute(*grid, startX, startY, targetX, targetY);
            CGame::PostToMainThread([route = std::move(route), requestGeneration]() mutable {
                if (requestGeneration != g_routeGeneration) return;
                g_routeCalculating = false;
                if (!g_destinationActive)
                {
                    g_roadRoute.clear();
                    return;
                }
                g_roadRoute = std::move(route);
                g_routeProgressSegment = 0;
            });
        }).detach();
    }

    bool FindClosestRemainingRouteProjection(float playerX, float playerY, RouteProjection& result)
    {
        if (g_roadRoute.size() < 2) return false;

        const size_t lastSegment = g_roadRoute.size() - 2;
        const size_t firstSegment = std::min(g_routeProgressSegment, lastSegment);
        const size_t finalSegment = std::min(lastSegment, firstSegment + 64);
        result.segment = firstSegment;
        result.segmentProjection = 0.0f;
        result.distanceSquared = std::numeric_limits<float>::infinity();
        for (size_t index = firstSegment; index <= finalSegment; ++index)
        {
            const WorldPoint& a = g_roadRoute[index];
            const WorldPoint& b = g_roadRoute[index + 1];
            const float dx = b.x - a.x;
            const float dy = b.y - a.y;
            const float lengthSquared = dx * dx + dy * dy;
            const float projection = lengthSquared > 0.001f
                ? std::clamp(((playerX - a.x) * dx + (playerY - a.y) * dy) / lengthSquared, 0.0f, 1.0f)
                : 0.0f;
            const float projectedX = a.x + dx * projection;
            const float projectedY = a.y + dy * projection;
            const float distance = DistanceSquared(playerX, playerY, projectedX, projectedY);
            if (distance >= result.distanceSquared) continue;
            result.distanceSquared = distance;
            result.segment = index;
            result.segmentProjection = projection;
        }
        return std::isfinite(result.distanceSquared);
    }

    void ClearActiveDestination()
    {
        g_destinationActive = false;
        g_roadRoute.clear();
        g_routeProgressSegment = 0;
        g_routeCalculating = false;
        g_nextRouteRecalculationTick = 0;
        ++g_routeGeneration;
    }

    bool MaybeClearArrivedDestination(float playerX, float playerY)
    {
        if (!g_destinationActive) return false;
        const float targetX = g_destinationUv.x * kWorldSize - kWorldHalf;
        const float targetY = kWorldHalf - g_destinationUv.y * kWorldSize;
        if (DistanceSquared(playerX, playerY, targetX, targetY) > kDestinationArrivalDistance * kDestinationArrivalDistance)
            return false;

        ClearActiveDestination();
        FLog("NexionMiniMap: destino alcancado, rota encerrada");
        return true;
    }

    void MaybeRecalculateRoadRoute(float playerX, float playerY)
    {
        if (!g_destinationActive || g_routeCalculating || !g_gpsGrid || g_roadRoute.size() < 2) return;

        RouteProjection projection;
        if (!FindClosestRemainingRouteProjection(playerX, playerY, projection)) return;
        if (projection.distanceSquared <= kRouteDeviationDistance * kRouteDeviationDistance) return;

        const uint32_t now = GetTickCount();
        if (now < g_nextRouteRecalculationTick) return;
        g_nextRouteRecalculationTick = now + kRouteRecalculationCooldownMs;
        StartRoadRouteCalculationForDestination();
    }

    void UpdateRouteProgress(float playerX, float playerY)
    {
        if (g_roadRoute.size() < 2) return;
        RouteProjection projection;
        if (!FindClosestRemainingRouteProjection(playerX, playerY, projection)) return;
        const size_t lastSegment = g_roadRoute.size() - 2;
        g_routeProgressSegment = std::max(g_routeProgressSegment, projection.segment);
        if (projection.segmentProjection > 0.82f && g_routeProgressSegment < lastSegment)
            ++g_routeProgressSegment;
    }

    float ComputeRemainingRouteMeters()
    {
        if (g_roadRoute.size() < 2) return 0.0f;
        const size_t start = std::min(g_routeProgressSegment, g_roadRoute.size() - 2);
        float total = 0.0f;
        for (size_t i = start; i + 1 < g_roadRoute.size(); ++i)
        {
            const float dx = g_roadRoute[i + 1].x - g_roadRoute[i].x;
            const float dy = g_roadRoute[i + 1].y - g_roadRoute[i].y;
            total += std::sqrt(dx * dx + dy * dy);
        }
        return total;
    }

    ImU32 ToImGuiColor(uint32_t sampColor)
    {
        const uint8_t red = static_cast<uint8_t>((sampColor >> 24) & 0xFF);
        const uint8_t green = static_cast<uint8_t>((sampColor >> 16) & 0xFF);
        const uint8_t blue = static_cast<uint8_t>((sampColor >> 8) & 0xFF);
        uint8_t alpha = static_cast<uint8_t>(sampColor & 0xFF);
        if (alpha == 0) alpha = 255;
        return IM_COL32(red, green, blue, alpha);
    }

    bool EnsureMapTexture()
    {
        if (g_mapTexture && g_mapTexture->raster)
            return true;

        const uint32_t now = GetTickCount();
        if (now < g_nextTextureLoadAttempt)
            return false;

        g_nextTextureLoadAttempt = now + 30000;
        if (!RwImageCreate || !RwImageAllocatePixels || !RwImageDestroy ||
            !RwRasterCreate || !RwRasterSetFromImage || !RwTextureCreate)
            return false;

        RwImage* image = RwImageCreate(kMapWidth, kMapHeight, 32);
        if (!image || !RwImageAllocatePixels(image) || !image->cpPixels || image->stride < kMapWidth * kMapBytesPerPixel)
        {
            if (image) RwImageDestroy(image);
            return false;
        }
        bool readSucceeded = false;
        {
            std::lock_guard<std::mutex> lock(g_assetsMutex);
            AAsset* asset = g_assetsManager ? AAssetManager_open(g_assetsManager, "imperio_radar/mapa.rgba", AASSET_MODE_STREAMING) : nullptr;
            if (asset)
            {
                if (AAsset_getLength64(asset) == static_cast<off64_t>(kMapWidth * kMapHeight * kMapBytesPerPixel))
                {
                    readSucceeded = imperio::lerRgba([&](uint8_t* dst, size_t n) {
                        return AAsset_read(asset, dst, n);
                    }, image->cpPixels, static_cast<size_t>(image->stride), kMapWidth, kMapHeight);
                }
                AAsset_close(asset);
            }
        }
        if (!readSucceeded)
        {
            RwImageDestroy(image);
            return false;
        }

        RwRaster* raster = RwRasterCreate(kMapWidth, kMapHeight, 32, rwRASTERFORMAT8888 | rwRASTERTYPETEXTURE);
        if (!raster || !RwRasterSetFromImage(raster, image))
        {
            if (raster && RwRasterDestroy) RwRasterDestroy(raster);
            RwImageDestroy(image);
            return false;
        }
        RwImageDestroy(image);

        g_mapTexture = RwTextureCreate(raster);
        if (!g_mapTexture)
        {
            if (RwRasterDestroy) RwRasterDestroy(raster);
            return false;
        }

        RwTextureSetFilterMode(g_mapTexture, rwFILTERLINEAR);
        return true;
    }

    bool EnsureDestinationMarkerTexture()
    {
        if (g_destinationMarkerTexture && g_destinationMarkerTexture->raster)
            return true;

        const uint32_t now = GetTickCount();
        if (now < g_nextDestinationMarkerLoadAttempt)
            return false;

        g_nextDestinationMarkerLoadAttempt = now + 30000;
        if (!RwImageCreate || !RwImageAllocatePixels || !RwImageDestroy ||
            !RwRasterCreate || !RwRasterSetFromImage || !RwTextureCreate)
            return false;

        RwImage* image = RwImageCreate(kDestinationMarkerWidth, kDestinationMarkerHeight, 32);
        if (!image || !RwImageAllocatePixels(image) || !image->cpPixels)
        {
            if (image) RwImageDestroy(image);
            return false;
        }

        bool readSucceeded = false;
        {
            std::lock_guard<std::mutex> lock(g_assetsMutex);
            AAsset* asset = g_assetsManager ? AAssetManager_open(g_assetsManager, "imperio_radar/marker.rgba", AASSET_MODE_STREAMING) : nullptr;
            if (asset)
            {
                const off64_t expected = static_cast<off64_t>(kDestinationMarkerWidth * kDestinationMarkerHeight * kMapBytesPerPixel);
                if (AAsset_getLength64(asset) == expected)
                {
                    readSucceeded = imperio::lerRgba([&](uint8_t* dst, size_t n) {
                        return AAsset_read(asset, dst, n);
                    }, image->cpPixels, static_cast<size_t>(image->stride), kDestinationMarkerWidth, kDestinationMarkerHeight);
                }
                AAsset_close(asset);
            }
        }
        if (!readSucceeded)
        {
            RwImageDestroy(image);
            return false;
        }

        RwRaster* raster = RwRasterCreate(kDestinationMarkerWidth, kDestinationMarkerHeight, 32,
                                          rwRASTERFORMAT8888 | rwRASTERTYPETEXTURE);
        if (!raster || !RwRasterSetFromImage(raster, image))
        {
            if (raster && RwRasterDestroy) RwRasterDestroy(raster);
            RwImageDestroy(image);
            return false;
        }
        RwImageDestroy(image);

        g_destinationMarkerTexture = RwTextureCreate(raster);
        if (!g_destinationMarkerTexture)
        {
            if (RwRasterDestroy) RwRasterDestroy(raster);
            return false;
        }

        RwTextureSetFilterMode(g_destinationMarkerTexture, rwFILTERLINEAR);
        return true;
    }

    void DrawDestinationMarker(ImDrawList* draw, const ImVec2& position, float size)
    {
        if (!draw) return;
        if (g_destinationMarkerTexture && g_destinationMarkerTexture->raster)
        {
            const float half = size * 0.5f;
            draw->AddImage(reinterpret_cast<ImTextureID>(g_destinationMarkerTexture->raster),
                           ImVec2(position.x - half, position.y - half),
                           ImVec2(position.x + half, position.y + half),
                           ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), IM_COL32_WHITE);
            return;
        }
        // Pino GPS vetorial caso a textura não esteja disponível
        const float r = size * 0.34f;
        const ImVec2 head(position.x, position.y - size * 0.28f);
        draw->AddTriangleFilled(ImVec2(head.x - r * 0.85f, head.y + r * 0.35f),
                                ImVec2(head.x + r * 0.85f, head.y + r * 0.35f),
                                ImVec2(position.x, position.y + size * 0.32f),
                                IM_COL32(230, 46, 58, 255));
        draw->AddCircleFilled(head, r, IM_COL32(230, 46, 58, 255), 20);
        draw->AddCircle(head, r, IM_COL32_WHITE, 20, std::max(1.5f, size * 0.07f));
        draw->AddCircleFilled(head, r * 0.38f, IM_COL32_WHITE, 16);
    }

    RwTexture* EnsureServerBlipTexture(uint8_t type)
    {
        if (type == 0 || type >= kServerBlipTextureCount)
            return nullptr;

        RwTexture*& texture = g_serverBlipTextures[type];
        if (texture && texture->raster)
            return texture;

        const uint32_t now = GetTickCount();
        if (now < g_nextServerBlipTextureLoadAttempt[type])
            return nullptr;
        g_nextServerBlipTextureLoadAttempt[type] = now + 30000;

        if (!g_pszStorage || !RwImageCreate || !RwImageAllocatePixels || !RwImageDestroy ||
            !RwRasterCreate || !RwRasterSetFromImage || !RwTextureCreate)
            return nullptr;

        char assetPath[512]{};
        std::snprintf(assetPath, sizeof(assetPath), "%sSAMP/nexion_radar/blips/blip_%u.rgba", g_pszStorage,
                      static_cast<unsigned int>(type));
        std::FILE* asset = std::fopen(assetPath, "rb");
        if (!asset)
            return nullptr;

        RwImage* image = RwImageCreate(kServerBlipIconWidth, kServerBlipIconHeight, 32);
        if (!image || !RwImageAllocatePixels(image) || !image->cpPixels)
        {
            if (image) RwImageDestroy(image);
            std::fclose(asset);
            return nullptr;
        }

        const size_t rowBytes = static_cast<size_t>(kServerBlipIconWidth) * kMapBytesPerPixel;
        bool readSucceeded = true;
        for (int row = 0; row < kServerBlipIconHeight; ++row)
        {
            uint8_t* rowPixels = image->cpPixels + static_cast<size_t>(row) * image->stride;
            if (std::fread(rowPixels, 1, rowBytes, asset) != rowBytes)
            {
                readSucceeded = false;
                break;
            }
        }
        std::fclose(asset);

        if (!readSucceeded)
        {
            RwImageDestroy(image);
            return nullptr;
        }

        RwRaster* raster = RwRasterCreate(kServerBlipIconWidth, kServerBlipIconHeight, 32,
                                          rwRASTERFORMAT8888 | rwRASTERTYPETEXTURE);
        if (!raster || !RwRasterSetFromImage(raster, image))
        {
            if (raster && RwRasterDestroy) RwRasterDestroy(raster);
            RwImageDestroy(image);
            return nullptr;
        }
        RwImageDestroy(image);

        texture = RwTextureCreate(raster);
        if (!texture)
        {
            if (RwRasterDestroy) RwRasterDestroy(raster);
            return nullptr;
        }
        RwTextureSetFilterMode(texture, rwFILTERLINEAR);
        return texture;
    }

    void DrawServerBlip(ImDrawList* draw, const ServerBlip& blip, const ImVec2& position,
                        float texturedSize, float fallbackRadius)
    {
        if (!draw) return;

        RwTexture* texture = EnsureServerBlipTexture(blip.type);
        if (texture && texture->raster)
        {
            const float half = texturedSize * 0.5f;
            draw->AddImage(reinterpret_cast<ImTextureID>(texture->raster),
                           ImVec2(position.x - half, position.y - half),
                           ImVec2(position.x + half, position.y + half),
                           ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), ToImGuiColor(blip.color));
            return;
        }

        draw->AddCircleFilled(position, fallbackRadius, IM_COL32(12, 14, 18, 220), 12);
        draw->AddCircleFilled(position, fallbackRadius - 1.3f, ToImGuiColor(blip.color), 12);
    }

    RwTexture* ImperioIconTexture(unsigned tipo)
    {
        static RwTexture* textures[8]{};
        static uint32_t retry[8]{};
        int number = -1;
        switch (tipo)
        {
            case 0: number = 83; break;
            case 1: number = 84; break;
            case 3: number = 87; break;
            case 14: number = 82; break;
            case 15: number = 85; break;
            case 16: number = 80; break;
            case 17: number = 81; break;
            case 18: number = 86; break;
        }
        if (number < 0) return nullptr;
        int index = number - 80;
        if (textures[index] && textures[index]->raster) return textures[index];
        uint32_t now = GetTickCount();
        if (now < retry[index]) return nullptr;
        retry[index] = now + 30000;
        if (!RwImageCreate || !RwImageAllocatePixels || !RwImageDestroy ||
            !RwRasterCreate || !RwRasterSetFromImage || !RwTextureCreate)
            return nullptr;
        RwImage* image = RwImageCreate(64, 64, 32);
        if (!image || !RwImageAllocatePixels(image) || !image->cpPixels || image->stride < 256)
        {
            if (image) RwImageDestroy(image);
            return nullptr;
        }
        bool ok = false;
        {
            std::lock_guard<std::mutex> lock(g_assetsMutex);
            char name[64];
            std::snprintf(name, sizeof(name), "imperio_radar/m%d.rgba", number);
            AAsset* asset = g_assetsManager ? AAssetManager_open(g_assetsManager, name, AASSET_MODE_STREAMING) : nullptr;
            if (asset)
            {
                if (AAsset_getLength64(asset) == 64 * 64 * 4)
                    ok = imperio::lerRgba([&](uint8_t* dst, size_t n) { return AAsset_read(asset, dst, n); },
                                          image->cpPixels, static_cast<size_t>(image->stride), 64, 64);
                AAsset_close(asset);
            }
        }
        if (!ok) { RwImageDestroy(image); return nullptr; }
        RwRaster* raster = RwRasterCreate(64, 64, 32, rwRASTERFORMAT8888 | rwRASTERTYPETEXTURE);
        if (!raster || !RwRasterSetFromImage(raster, image))
        {
            if (raster && RwRasterDestroy) RwRasterDestroy(raster);
            RwImageDestroy(image);
            return nullptr;
        }
        RwImageDestroy(image);
        textures[index] = RwTextureCreate(raster);
        if (!textures[index]) { if (RwRasterDestroy) RwRasterDestroy(raster); return nullptr; }
        RwTextureSetFilterMode(textures[index], rwFILTERLINEAR);
        return textures[index];
    }

    void DrawImperioPoint(ImDrawList* draw, unsigned tipo, const ImVec2& pos, float size)
    {
        RwTexture* t = ImperioIconTexture(tipo);
        if (t && t->raster)
        {
            const float half = size * 0.5f;
            draw->AddImage(reinterpret_cast<ImTextureID>(t->raster),
                           ImVec2(pos.x - half, pos.y - half),
                           ImVec2(pos.x + half, pos.y + half));
            return;
        }
        static const int cores[] = { -50361, -12939777, -670440, -13648049, -14770589, -25301, -4611206, -38187,
            -9728477, -1002496, -20480, -32982, -8549738, -8758017, -13382401, -41032, -11183777, -24765,
            -3573205, -16727384, -2842601, -2075843, -2875334, -54485, -11884289, -5206697, -7443000, -13710223,
            -7695197, -14276, -16723457, -9733494, -14276, -29670, -4883457, -11264, -13919233, -6643546 };
        static const char letras[] = "HPGBCADTQCPOEHLRAFBCLAJAHMFVVMEEMENUOO";
        if (tipo >= 38) return;
        const uint32_t color = static_cast<uint32_t>(cores[tipo]);
        const float r = size * 0.5f;
        draw->AddCircleFilled(pos, r, IM_COL32((color >> 16) & 255, (color >> 8) & 255, color & 255, 255), 24);
        draw->AddCircle(pos, r, IM_COL32_WHITE, 24, 1.0f);
        const char text[2] = { letras[tipo], 0 };
        ImFont* font = ImGui::GetFont();
        const float fs = size * 0.58f;
        const ImVec2 ext = font->CalcTextSizeA(fs, FLT_MAX, 0, text);
        draw->AddText(font, fs, ImVec2(pos.x - ext.x / 2, pos.y - ext.y / 2), IM_COL32_WHITE, text);
    }

    CPlaceable* GetRadarSubject(CPlayerPed* playerPed, bool& inVehicle)
    {
        inVehicle = false;
        if (!playerPed || !playerPed->m_pPed)
            return nullptr;

        if (playerPed->IsInVehicle())
        {
            CVehicle* vehicle = playerPed->GetCurrentVehicle();
            if (vehicle && vehicle->m_pVehicle)
            {
                inVehicle = true;
                return vehicle->m_pVehicle;
            }
        }
        return playerPed->m_pPed;
    }

    float GetMiniMapHeading(CPlaceable* subject)
    {
        if (!subject) return 0.0f;
        float heading = subject->GetHeading();
        CPhysical* physical = static_cast<CPhysical*>(subject);
        const CVector& movement = physical->GetMoveSpeed();
        if (movement.x * movement.x + movement.y * movement.y > 0.0004f)
            return heading;

        const CVector& cameraFront = CCamera::GetActiveCamera().Front;
        if (cameraFront.x * cameraFront.x + cameraFront.y * cameraFront.y > 0.0001f)
            heading = std::atan2(-cameraFront.x, cameraFront.y);
        return heading;
    }

    void GetSmoothedMiniMapMotion(float targetHeading, bool inVehicle, float& heading, float& worldRange)
    {
        const float targetRange = inVehicle ? kVehicleRange : kOnFootRange;
        const uint32_t now = GetTickCount();

        if (!g_miniMapMotionInitialized || now - g_lastMiniMapMotionTick > 250)
        {
            g_miniMapMotionInitialized = true;
            g_smoothedMiniMapHeading = targetHeading;
            g_smoothedMiniMapWorldRange = targetRange;
            g_lastMiniMapMotionTick = now;
            heading = targetHeading;
            worldRange = targetRange;
            return;
        }

        const float deltaSeconds = std::min(0.10f, static_cast<float>(now - g_lastMiniMapMotionTick) * 0.001f);
        g_lastMiniMapMotionTick = now;

        const float zoomBlend = 1.0f - std::exp(-3.0f * deltaSeconds);
        const float headingBlend = 1.0f - std::exp(-14.0f * deltaSeconds);
        g_smoothedMiniMapWorldRange += (targetRange - g_smoothedMiniMapWorldRange) * zoomBlend;

        float shortestAngle = std::fmod(targetHeading - g_smoothedMiniMapHeading + kPi, kPi * 2.0f);
        if (shortestAngle < 0.0f) shortestAngle += kPi * 2.0f;
        shortestAngle -= kPi;
        g_smoothedMiniMapHeading += shortestAngle * headingBlend;

        heading = g_smoothedMiniMapHeading;
        worldRange = g_smoothedMiniMapWorldRange;
    }

    void DrawMapTexture(ImDrawList* draw, const ImVec2& center, float radius, float mapU, float mapV, float heading, float worldRange)
    {
        constexpr int kSegments = 28;
        constexpr int kRings = 3;
        const float sinHeading = std::sin(heading);
        const float cosHeading = std::cos(heading);
        const float worldToUv = worldRange / kWorldSize;
        const ImTextureID texture = reinterpret_cast<ImTextureID>(g_mapTexture->raster);

        float cosSeg[kSegments + 1];
        float sinSeg[kSegments + 1];
        constexpr float kAngleStep = (2.0f * kPi) / static_cast<float>(kSegments);
        for (int i = 0; i <= kSegments; ++i)
        {
            const float a = -kPi + kAngleStep * static_cast<float>(i);
            cosSeg[i] = std::cos(a);
            sinSeg[i] = std::sin(a);
        }

        for (int ring = 0; ring < kRings; ++ring)
        {
            const float inner = radius * static_cast<float>(ring) / static_cast<float>(kRings);
            const float outer = radius * static_cast<float>(ring + 1) / static_cast<float>(kRings);

            for (int segment = 0; segment < kSegments; ++segment)
            {
                const ImVec2 p0(center.x + cosSeg[segment] * inner, center.y + sinSeg[segment] * inner);
                const ImVec2 p1(center.x + cosSeg[segment] * outer, center.y + sinSeg[segment] * outer);
                const ImVec2 p2(center.x + cosSeg[segment + 1] * outer, center.y + sinSeg[segment + 1] * outer);
                const ImVec2 p3(center.x + cosSeg[segment + 1] * inner, center.y + sinSeg[segment + 1] * inner);

                const float qx0 = (p0.x - center.x) / radius;
                const float qy0 = (p0.y - center.y) / radius;
                const ImVec2 uv0(std::clamp(mapU + (cosHeading * qx0 + sinHeading * qy0) * worldToUv, 0.0f, 1.0f),
                                 std::clamp(mapV + (-sinHeading * qx0 + cosHeading * qy0) * worldToUv, 0.0f, 1.0f));
                const float qx1 = (p1.x - center.x) / radius;
                const float qy1 = (p1.y - center.y) / radius;
                const ImVec2 uv1(std::clamp(mapU + (cosHeading * qx1 + sinHeading * qy1) * worldToUv, 0.0f, 1.0f),
                                 std::clamp(mapV + (-sinHeading * qx1 + cosHeading * qy1) * worldToUv, 0.0f, 1.0f));
                const float qx2 = (p2.x - center.x) / radius;
                const float qy2 = (p2.y - center.y) / radius;
                const ImVec2 uv2(std::clamp(mapU + (cosHeading * qx2 + sinHeading * qy2) * worldToUv, 0.0f, 1.0f),
                                 std::clamp(mapV + (-sinHeading * qx2 + cosHeading * qy2) * worldToUv, 0.0f, 1.0f));
                const float qx3 = (p3.x - center.x) / radius;
                const float qy3 = (p3.y - center.y) / radius;
                const ImVec2 uv3(std::clamp(mapU + (cosHeading * qx3 + sinHeading * qy3) * worldToUv, 0.0f, 1.0f),
                                 std::clamp(mapV + (-sinHeading * qx3 + cosHeading * qy3) * worldToUv, 0.0f, 1.0f));

                draw->AddImageQuad(texture, p0, p1, p2, p3, uv0, uv1, uv2, uv3, IM_COL32_WHITE);
            }
        }
    }

    void DrawServerBlips(ImDrawList* draw, const ImVec2& center, float radius, float playerX, float playerY, float heading, float worldRange)
    {
        const float sinHeading = std::sin(heading);
        const float cosHeading = std::cos(heading);
        const float hudScale = radius / 146.0f;
        const float texturedSize = 17.0f * hudScale;
        const float edge = radius - texturedSize * 0.5f - 4.0f * hudScale;
        const float visibilityRangeSquared = g_miniMapBlipVisibilityRange * g_miniMapBlipVisibilityRange;

        for (const ServerBlip& blip : g_serverBlips)
        {
            if (!blip.active) continue;
            const float dx = blip.x - playerX;
            const float dy = blip.y - playerY;
            if (dx * dx + dy * dy > visibilityRangeSquared) continue;
            float screenX = (cosHeading * dx + sinHeading * dy) * radius / worldRange;
            float screenY = (sinHeading * dx - cosHeading * dy) * radius / worldRange;
            const float distance = std::sqrt(screenX * screenX + screenY * screenY);
            if (distance > edge && distance > 0.001f)
            {
                const float factor = edge / distance;
                screenX *= factor;
                screenY *= factor;
            }
            const ImVec2 pos(center.x + screenX, center.y + screenY);
            const float fallbackRadius = (blip.type == 0 ? 4.5f : 6.0f) * hudScale;
            DrawServerBlip(draw, blip, pos, texturedSize, fallbackRadius);
        }

        if (auto points = g_imperioPontos.snapshot())
        {
            const float size = std::max(5.0f, 17.0f * hudScale);
            const float clip = std::max(0.0f, radius - size * 0.5f);
            for (const auto& p : *points)
            {
                if (!imperio::IconesRadar::visivelNoMini(p.tipo)) continue;
                const float dx = p.x - playerX, dy = p.y - playerY;
                const float x = (cosHeading * dx + sinHeading * dy) * radius / worldRange;
                const float y = (sinHeading * dx - cosHeading * dy) * radius / worldRange;
                if (x * x + y * y <= clip * clip)
                    DrawImperioPoint(draw, p.tipo, ImVec2(center.x + x, center.y + y), size);
            }
        }
    }

    bool ClipLineToCircle(const ImVec2& center, float radius, ImVec2& start, ImVec2& end)
    {
        const float ax = start.x - center.x;
        const float ay = start.y - center.y;
        const float dx = end.x - start.x;
        const float dy = end.y - start.y;
        const float a = dx * dx + dy * dy;
        if (a < 0.0001f)
            return ax * ax + ay * ay <= radius * radius;

        const float b = 2.0f * (ax * dx + ay * dy);
        const float c = ax * ax + ay * ay - radius * radius;
        const float discriminant = b * b - 4.0f * a * c;
        if (discriminant < 0.0f) return false;

        const float root = std::sqrt(discriminant);
        const float enter = (-b - root) / (2.0f * a);
        const float exit = (-b + root) / (2.0f * a);
        const float from = std::max(0.0f, std::min(enter, exit));
        const float to = std::min(1.0f, std::max(enter, exit));
        if (from > to) return false;

        const ImVec2 originalStart = start;
        start = ImVec2(originalStart.x + dx * from, originalStart.y + dy * from);
        end = ImVec2(originalStart.x + dx * to, originalStart.y + dy * to);
        return true;
    }

    void DrawRoadRouteOnMiniMap(ImDrawList* draw, const ImVec2& center, float radius,
                                float playerX, float playerY, float heading, float worldRange)
    {
        if (g_roadRoute.size() < 2) return;

        const float sinHeading = std::sin(heading);
        const float cosHeading = std::cos(heading);
        const auto worldToRadar = [&](float worldX, float worldY) {
            const float dx = worldX - playerX;
            const float dy = worldY - playerY;
            return ImVec2(center.x + (cosHeading * dx + sinHeading * dy) * radius / worldRange,
                          center.y + (sinHeading * dx - cosHeading * dy) * radius / worldRange);
        };

        const size_t lastSegment = g_roadRoute.size() - 2;
        const size_t firstSegment = std::min(g_routeProgressSegment, lastSegment);
        const size_t finalSegment = std::min(lastSegment, firstSegment + 120);
        for (size_t index = firstSegment; index <= finalSegment; ++index)
        {
            ImVec2 segmentStart = worldToRadar(g_roadRoute[index].x, g_roadRoute[index].y);
            ImVec2 segmentEnd = worldToRadar(g_roadRoute[index + 1].x, g_roadRoute[index + 1].y);
            if (!ClipLineToCircle(center, radius - 6.0f, segmentStart, segmentEnd)) continue;

            draw->AddLine(segmentStart, segmentEnd, kRouteOutlineColor, 5.4f);
            draw->AddLine(segmentStart, segmentEnd, kRouteLineColor, 3.0f);
        }
    }

    void DrawDestinationOnMiniMap(ImDrawList* draw, const ImVec2& center, float radius,
                                  float playerX, float playerY, float heading, float worldRange)
    {
        if (!g_destinationActive || MaybeClearArrivedDestination(playerX, playerY)) return;

        MaybeRecalculateRoadRoute(playerX, playerY);
        UpdateRouteProgress(playerX, playerY);
        DrawRoadRouteOnMiniMap(draw, center, radius, playerX, playerY, heading, worldRange);

        const float sinHeading = std::sin(heading);
        const float cosHeading = std::cos(heading);
        const float edge = radius - 10.0f;
        const float targetX = g_destinationUv.x * kWorldSize - kWorldHalf;
        const float targetY = kWorldHalf - g_destinationUv.y * kWorldSize;
        const float dx = targetX - playerX;
        const float dy = targetY - playerY;
        float screenX = (cosHeading * dx + sinHeading * dy) * radius / worldRange;
        float screenY = (sinHeading * dx - cosHeading * dy) * radius / worldRange;
        const float distance = std::sqrt(screenX * screenX + screenY * screenY);
        if (distance > edge && distance > 0.001f)
        {
            const float factor = edge / distance;
            screenX *= factor;
            screenY *= factor;
        }
        DrawDestinationMarker(draw, ImVec2(center.x + screenX, center.y + screenY), 22.0f);
    }

    float GetHudScale(const ImVec2& display)
    {
        float scale = display.x / 1920.0f;
        const float verticalScale = display.y / 1080.0f;
        if (verticalScale < scale) scale = verticalScale;
        return scale > 0.0f ? scale : 1.0f;
    }

    float GetLargeMapLayerSize(const ImVec2& display)
    {
        return std::max(display.x, display.y) * 1.35f * g_largeMapZoom;
    }

    void ClampLargeMapCenter(const ImVec2& display)
    {
        const float layerSize = GetLargeMapLayerSize(display);
        const float halfSpanX = display.x / (2.0f * layerSize);
        const float halfSpanY = display.y / (2.0f * layerSize);
        const float minX = halfSpanX >= 0.5f ? 0.5f : halfSpanX;
        const float maxX = halfSpanX >= 0.5f ? 0.5f : 1.0f - halfSpanX;
        const float minY = halfSpanY >= 0.5f ? 0.5f : halfSpanY;
        const float maxY = halfSpanY >= 0.5f ? 0.5f : 1.0f - halfSpanY;
        g_largeMapCenterUv.x = std::clamp(g_largeMapCenterUv.x, minX, maxX);
        g_largeMapCenterUv.y = std::clamp(g_largeMapCenterUv.y, minY, maxY);
    }

    void CenterLargeMapOnPlayer()
    {
        if (pGame)
        {
            CPlayerPed* playerPed = pGame->FindPlayerPed();
            bool inVehicle = false;
            CPlaceable* subject = GetRadarSubject(playerPed, inVehicle);
            if (subject)
            {
                const CVector& position = subject->GetPosition();
                g_largeMapCenterUv.x = std::clamp((position.x + kWorldHalf) / kWorldSize, 0.0f, 1.0f);
                g_largeMapCenterUv.y = std::clamp((kWorldHalf - position.y) / kWorldSize, 0.0f, 1.0f);
                if (g_lastDisplaySize.x > 0.0f) ClampLargeMapCenter(g_lastDisplaySize);
                return;
            }
        }
        g_largeMapCenterUv = ImVec2(0.5f, 0.65f);
        if (g_lastDisplaySize.x > 0.0f) ClampLargeMapCenter(g_lastDisplaySize);
    }

    bool GetLargeMapPinchDistance(float& distance)
    {
        int first = -1, second = -1;
        for (int i = 0; i < kLargeMapTouchCount; ++i)
        {
            if (!g_largeMapTouchDown[i]) continue;
            if (first < 0) first = i;
            else { second = i; break; }
        }
        if (first < 0 || second < 0) return false;
        const float dx = g_largeMapTouchPosition[first].x - g_largeMapTouchPosition[second].x;
        const float dy = g_largeMapTouchPosition[first].y - g_largeMapTouchPosition[second].y;
        distance = std::sqrt(dx * dx + dy * dy);
        return distance > 3.0f;
    }

    void ResetLargeMapTouches()
    {
        g_largeMapTouchDown.fill(false);
        g_largeMapTouchMoved.fill(false);
        g_largeMapDragging = false;
        g_largeMapPinching = false;
        g_largeMapPinchDistance = 0.0f;
    }

    struct MapControlsRects
    {
        ImVec2 closeStart, closeEnd;
        ImVec2 clearStart, clearEnd;
        ImVec2 zoomInCenter, zoomOutCenter, recenterCenter;
        float circleBtnRadius;
    };

    MapControlsRects GetMapControlsRects(const ImVec2& display, float scale)
    {
        MapControlsRects r{};
        r.closeStart = ImVec2(36.0f * scale, display.y - 84.0f * scale);
        r.closeEnd = ImVec2(r.closeStart.x + 150.0f * scale, r.closeStart.y + 52.0f * scale);

        r.clearStart = ImVec2(r.closeEnd.x + 16.0f * scale, r.closeStart.y);
        r.clearEnd = ImVec2(r.clearStart.x + 188.0f * scale, r.closeEnd.y);

        r.circleBtnRadius = 32.0f * scale;
        const float rightX = display.x - 54.0f * scale;
        const float midY = display.y * 0.5f;
        const float stepY = 82.0f * scale;
        r.zoomInCenter = ImVec2(rightX, midY - stepY);
        r.zoomOutCenter = ImVec2(rightX, midY);
        r.recenterCenter = ImVec2(rightX, midY + stepY);
        return r;
    }

    bool InsideRect(const ImVec2& p, const ImVec2& a, const ImVec2& b)
    {
        return p.x >= a.x && p.x <= b.x && p.y >= a.y && p.y <= b.y;
    }

    bool InsideCircle(const ImVec2& p, const ImVec2& c, float radius)
    {
        const float dx = p.x - c.x;
        const float dy = p.y - c.y;
        return dx * dx + dy * dy <= radius * radius;
    }

    void DrawPillButton(ImDrawList* draw, const ImVec2& a, const ImVec2& b, ImU32 bg,
                        const char* label, float fontSize, float scale)
    {
        draw->AddRectFilled(a, b, bg, 12.0f * scale);
        draw->AddRect(a, b, IM_COL32(255, 255, 255, 55), 12.0f * scale, 0, 1.5f * scale);
        const ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(fontSize, 2000.0f * scale, 0.0f, label);
        const ImVec2 tp(a.x + (b.x - a.x - ts.x) * 0.5f, a.y + (b.y - a.y - ts.y) * 0.5f);
        draw->AddText(ImGui::GetFont(), fontSize, ImVec2(tp.x + 1.2f * scale, tp.y + 1.2f * scale),
                      IM_COL32(0, 0, 0, 190), label);
        draw->AddText(ImGui::GetFont(), fontSize, tp, IM_COL32(250, 251, 252, 255), label);
    }

    void DrawCircleControl(ImDrawList* draw, const ImVec2& center, float radius, const char* label, float scale)
    {
        draw->AddCircleFilled(center, radius, IM_COL32(14, 18, 25, 215), 28);
        draw->AddCircle(center, radius, IM_COL32(255, 255, 255, 75), 28, 1.6f * scale);
        const float fontSize = 26.0f * scale;
        const ImVec2 ts = ImGui::GetFont()->CalcTextSizeA(fontSize, 500.0f * scale, 0.0f, label);
        draw->AddText(ImGui::GetFont(), fontSize,
                      ImVec2(center.x - ts.x * 0.5f, center.y - ts.y * 0.5f),
                      IM_COL32(255, 255, 255, 255), label);
    }

    void DrawLargeMap(ImDrawList* draw, const ImVec2& display)
    {
        const float scale = GetHudScale(display);

        // Preenche 100% da tela com o azul do oceano do mapa para cobrir toda a tela.
        draw->AddRectFilled(ImVec2(0.0f, 0.0f), display, kOceanColor);

        ClampLargeMapCenter(display);
        const float mapSize = GetLargeMapLayerSize(display);
        const ImVec2 mapStart(display.x * 0.5f - g_largeMapCenterUv.x * mapSize,
                              display.y * 0.5f - g_largeMapCenterUv.y * mapSize);
        const ImVec2 mapEnd(mapStart.x + mapSize, mapStart.y + mapSize);
        draw->AddImage(reinterpret_cast<ImTextureID>(g_mapTexture->raster), mapStart, mapEnd,
                       ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f), IM_COL32_WHITE);

        const auto mapToScreen = [&](float uvX, float uvY) {
            return ImVec2(mapStart.x + uvX * mapSize, mapStart.y + uvY * mapSize);
        };
        const auto worldToScreen = [&](float worldX, float worldY) {
            return mapToScreen((worldX + kWorldHalf) / kWorldSize, (kWorldHalf - worldY) / kWorldSize);
        };
        const auto visible = [&](const ImVec2& point) {
            const float edge = 28.0f * scale;
            return point.x >= -edge && point.x <= display.x + edge &&
                   point.y >= -edge && point.y <= display.y + edge;
        };

        // Desenha blips do servidor e ícones Império
        for (const ServerBlip& blip : g_serverBlips)
        {
            if (!blip.active) continue;
            const ImVec2 pos = worldToScreen(blip.x, blip.y);
            if (!visible(pos)) continue;
            DrawServerBlip(draw, blip, pos, 22.0f * scale, (blip.type == 0 ? 5.5f : 7.0f) * scale);
        }

        if (auto points = g_imperioPontos.snapshot())
        {
            for (const auto& p : *points)
            {
                if (!imperio::IconesRadar::visivelNoMapa(p.tipo)) continue;
                const ImVec2 pos = worldToScreen(p.x, p.y);
                if (visible(pos)) DrawImperioPoint(draw, p.tipo, pos, 22.0f * scale);
            }
        }

        // Desenha a rota GPS ativa no mapa grande
        if (g_destinationActive)
        {
            if (g_roadRoute.size() >= 2)
            {
                const size_t firstSeg = std::min(g_routeProgressSegment, g_roadRoute.size() - 2);
                const float outlineW = std::max(4.0f, 7.0f * scale);
                const float lineW = std::max(2.2f, 3.8f * scale);
                for (size_t i = firstSeg; i + 1 < g_roadRoute.size(); ++i)
                {
                    const ImVec2 p0 = worldToScreen(g_roadRoute[i].x, g_roadRoute[i].y);
                    const ImVec2 p1 = worldToScreen(g_roadRoute[i + 1].x, g_roadRoute[i + 1].y);
                    draw->AddLine(p0, p1, kRouteOutlineColor, outlineW);
                    draw->AddLine(p0, p1, kRouteLineColor, lineW);
                }
            }

            const ImVec2 destPos = mapToScreen(g_destinationUv.x, g_destinationUv.y);
            if (visible(destPos))
                DrawDestinationMarker(draw, destPos, 36.0f * scale);
        }

        // Desenha a localização do jogador no mapa grande (halo + seta direcional nítida)
        if (pGame)
        {
            CPlayerPed* playerPed = pGame->FindPlayerPed();
            bool inVehicle = false;
            CPlaceable* subject = GetRadarSubject(playerPed, inVehicle);
            if (subject)
            {
                const CVector& position = subject->GetPosition();
                const ImVec2 center = worldToScreen(position.x, position.y);
                if (visible(center))
                {
                    draw->AddCircleFilled(center, 18.0f * scale, IM_COL32(255, 255, 255, 55), 24);
                    draw->AddCircle(center, 18.0f * scale, IM_COL32(255, 255, 255, 160), 24, 1.5f * scale);

                    const float size = 14.0f * scale;
                    const float angle = -subject->GetHeading() - kPi * 0.5f;
                    const ImVec2 forward(std::cos(angle) * size, std::sin(angle) * size);
                    const ImVec2 side(-std::sin(angle) * size * 0.68f, std::cos(angle) * size * 0.68f);
                    const ImVec2 back(-forward.x * 0.55f, -forward.y * 0.55f);
                    draw->AddTriangleFilled(ImVec2(center.x + forward.x, center.y + forward.y),
                                            ImVec2(center.x + back.x + side.x, center.y + back.y + side.y),
                                            ImVec2(center.x + back.x - side.x, center.y + back.y - side.y),
                                            IM_COL32(255, 255, 255, 255));
                    draw->AddTriangle(ImVec2(center.x + forward.x, center.y + forward.y),
                                      ImVec2(center.x + back.x + side.x, center.y + back.y + side.y),
                                      ImVec2(center.x + back.x - side.x, center.y + back.y - side.y),
                                      IM_COL32(14, 17, 22, 255), 2.0f * scale);
                }
            }
        }

        // Badge superior com distância da rota ou instrução
        const float badgeFont = 20.0f * scale;
        char infoText[96]{};
        if (g_destinationActive)
        {
            const float meters = ComputeRemainingRouteMeters();
            if (meters >= 1000.0f)
                std::snprintf(infoText, sizeof(infoText), "Rota ativa: %.1f km", meters / 1000.0f);
            else
                std::snprintf(infoText, sizeof(infoText), "Rota ativa: %d m", static_cast<int>(meters + 0.5f));
        }
        else
        {
            std::snprintf(infoText, sizeof(infoText), "Toque no mapa para marcar a rota");
        }
        const ImVec2 infoSize = ImGui::GetFont()->CalcTextSizeA(badgeFont, 1200.0f * scale, 0.0f, infoText);
        const float padX = 20.0f * scale;
        const float padY = 10.0f * scale;
        const ImVec2 badgeA((display.x - infoSize.x) * 0.5f - padX, 24.0f * scale);
        const ImVec2 badgeB((display.x + infoSize.x) * 0.5f + padX, 24.0f * scale + infoSize.y + padY * 2.0f);
        draw->AddRectFilled(badgeA, badgeB, g_destinationActive ? IM_COL32(215, 95, 18, 228) : IM_COL32(14, 18, 25, 205), 14.0f * scale);
        draw->AddText(ImGui::GetFont(), badgeFont, ImVec2(badgeA.x + padX, badgeA.y + padY),
                      IM_COL32(255, 255, 255, 255), infoText);

        // Botões de controle (Voltar, Limpar Rota, Zoom +, Zoom -, Centralizar)
        const MapControlsRects ctrl = GetMapControlsRects(display, scale);
        DrawPillButton(draw, ctrl.closeStart, ctrl.closeEnd, IM_COL32(16, 20, 28, 225), "Voltar", 21.0f * scale, scale);
        if (g_destinationActive)
        {
            DrawPillButton(draw, ctrl.clearStart, ctrl.clearEnd, IM_COL32(196, 44, 54, 228), "Limpar Rota", 20.0f * scale, scale);
        }

        DrawCircleControl(draw, ctrl.zoomInCenter, ctrl.circleBtnRadius, "+", scale);
        DrawCircleControl(draw, ctrl.zoomOutCenter, ctrl.circleBtnRadius, "-", scale);
        DrawCircleControl(draw, ctrl.recenterCenter, ctrl.circleBtnRadius, "Eu", scale);
    }
}

namespace NexionMiniMap
{
    static imperio::RadarLayout g_imperioViewport;
    static std::atomic<bool> g_imperioRadarVisivel{ true };
    static jlong g_imperioGeneration = 0;
    static jlong g_imperioSession = 0;

    jlong SetImperioAssets(JNIEnv* env, jobject assets, jlong session)
    {
        if (!env) return 0;
        jobject next = assets ? env->NewGlobalRef(assets) : nullptr;
        if (assets && !next) return 0;
        AAssetManager* manager = next ? AAssetManager_fromJava(env, next) : nullptr;
        if (next && !manager) { env->DeleteGlobalRef(next); return 0; }
        std::lock_guard<std::mutex> lock(g_assetsMutex);
        if (!assets && (!session || session != g_imperioSession)) return 0;
        if (g_assetsGlobal) env->DeleteGlobalRef(g_assetsGlobal);
        g_assetsGlobal = next;
        g_assetsManager = manager;
        g_imperioViewport.limpar();
        g_imperioPontos.limpar();
        imperio::chatRecolhido.store(false);
        g_imperioRadarVisivel.store(true);
        if (!assets) { g_imperioSession = 0; return 0; }
        if (g_imperioGeneration == std::numeric_limits<jlong>::max())
        {
            env->DeleteGlobalRef(g_assetsGlobal);
            g_assetsGlobal = nullptr;
            g_assetsManager = nullptr;
            g_imperioSession = 0;
            return 0;
        }
        g_imperioSession = ++g_imperioGeneration;
        return g_imperioSession;
    }

    bool SetImperioViewport(jlong session, int x, int y, int radius, int width, int height)
    {
        std::lock_guard<std::mutex> lock(g_assetsMutex);
        if (!session || session != g_imperioSession) return false;
        return g_imperioViewport.publicar(x, y, radius, width, height);
    }

    bool SetImperioRadarVisivel(jlong session, bool visivel)
    {
        std::lock_guard<std::mutex> lock(g_assetsMutex);
        if (!session || session != g_imperioSession) return false;
        g_imperioRadarVisivel.store(visivel);
        return true;
    }

    bool SetImperioChatRecolhido(jlong session, bool oculto)
    {
        std::lock_guard<std::mutex> lock(g_assetsMutex);
        if (!session || session != g_imperioSession) return false;
        imperio::chatRecolhido.store(oculto);
        return true;
    }

    bool SetImperioPontos(jlong session, const float* values, std::size_t length)
    {
        std::lock_guard<std::mutex> lock(g_assetsMutex);
        if (!session || session != g_imperioSession) return false;
        return g_imperioPontos.substituir(values, length);
    }

    void SetServerBlip(uint8_t id, float x, float y, float z, uint8_t type, uint32_t color, uint8_t style)
    {
        if (id >= g_serverBlips.size()) return;
        g_serverBlips[id] = { true, x, y, z, type, color, style };
    }

    void RemoveServerBlip(uint8_t id)
    {
        if (id >= g_serverBlips.size()) return;
        g_serverBlips[id] = {};
    }

    void ClearServerBlips()
    {
        g_serverBlips.fill({});
    }

    float GetMiniMapBlipVisibilityRange()
    {
        return g_miniMapBlipVisibilityRange;
    }

    void SetMiniMapBlipVisibilityRange(float range)
    {
        g_miniMapBlipVisibilityRange = std::clamp(range, 200.0f, 1200.0f);
    }

    bool ShouldReplaceNativeRadar()
    {
        return true;
    }

    void OpenLargeMap()
    {
        if (!g_imperioRadarVisivel.load()) return;
        SetLargeMapOpenState(true);
        ResetLargeMapTouches();
        g_largeMapZoom = 1.0f;
        CenterLargeMapOnPlayer();
    }

    bool IsLargeMapOpen()
    {
        return g_largeMapOpen;
    }

    void Draw(ImDrawList* draw, const ImVec2& displaySize, float scale)
    {
        g_lastDisplaySize = displaySize;
        if (!draw || !pGame) return;
        if (!g_imperioRadarVisivel.load())
        {
            if (g_largeMapOpen) { SetLargeMapOpenState(false); ResetLargeMapTouches(); }
            return;
        }

        static bool s_hudLogoShown = false;
        if (!s_hudLogoShown)
        {
            s_hudLogoShown = true;
            if (pJavaWrapper) pJavaWrapper->SetNexionHudLogoVisible(false);
        }

        EnsureGpsGridLoaded();
        if (!EnsureMapTexture()) return;
        EnsureDestinationMarkerTexture();

        if (g_largeMapOpen)
        {
            DrawLargeMap(draw, displaySize);
            return;
        }

        CPlayerPed* playerPed = pGame->FindPlayerPed();
        bool inVehicle = false;
        CPlaceable* subject = GetRadarSubject(playerPed, inVehicle);
        if (!subject)
        {
            g_miniMapMotionInitialized = false;
            return;
        }

        const CVector& position = subject->GetPosition();
        const float targetHeading = GetMiniMapHeading(subject);
        float heading = targetHeading;
        float worldRange = inVehicle ? kVehicleRange : kOnFootRange;
        GetSmoothedMiniMapMotion(targetHeading, inVehicle, heading, worldRange);
        const float mapU = std::clamp((position.x + kWorldHalf) / kWorldSize, 0.0f, 1.0f);
        const float mapV = std::clamp((kWorldHalf - position.y) / kWorldSize, 0.0f, 1.0f);

        const auto viewport = g_imperioViewport.obter(displaySize.x, displaySize.y, scale);
        const float radius = viewport.raio;
        const ImVec2 center(viewport.x, viewport.y);
        scale = radius / 146.0f;

        DrawMapTexture(draw, center, radius, mapU, mapV, heading, worldRange);
        DrawServerBlips(draw, center, radius, position.x, position.y, heading, worldRange);
        DrawDestinationOnMiniMap(draw, center, radius, position.x, position.y, heading, worldRange);

        const float arrow = 11.0f * scale;
        const float arrowRotation = heading - subject->GetHeading();
        const float arrowSin = std::sin(arrowRotation);
        const float arrowCos = std::cos(arrowRotation);
        const auto rotateArrowPoint = [&](float x, float y) {
            return ImVec2(center.x + arrowCos * x - arrowSin * y,
                          center.y + arrowSin * x + arrowCos * y);
        };
        const ImVec2 arrowTop = rotateArrowPoint(0.0f, -arrow);
        const ImVec2 arrowLeft = rotateArrowPoint(-arrow * 0.72f, arrow * 0.72f);
        const ImVec2 arrowRight = rotateArrowPoint(arrow * 0.72f, arrow * 0.72f);
        draw->AddTriangleFilled(arrowTop, arrowLeft, arrowRight, IM_COL32(245, 247, 250, 255));
        draw->AddTriangle(arrowTop, arrowLeft, arrowRight, IM_COL32(17, 20, 25, 255), 1.8f * scale);

        draw->AddCircle(center, radius + 2.0f * scale, IM_COL32(245, 247, 250, 238), 64, 1.8f * scale);

        const char* north = "N";
        const float northDist = radius + 12.0f * scale;
        const float northX = center.x + std::sin(heading) * northDist;
        const float northY = center.y - std::cos(heading) * northDist;
        draw->AddText(ImGui::GetFont(), 13.0f * scale,
                      ImVec2(northX - 4.5f * scale, northY - 6.5f * scale),
                      IM_COL32(250, 250, 252, 235), north);
    }

    bool HandleTouch(int type, int pointerIndex, int x, int y)
    {
        if (g_lastDisplaySize.x <= 0.0f || g_lastDisplaySize.y <= 0.0f)
            return false;
        if (!g_imperioRadarVisivel.load() && g_largeMapOpen)
        {
            SetLargeMapOpenState(false);
            ResetLargeMapTouches();
        }

        const int pointer = std::clamp(pointerIndex, 0, kLargeMapTouchCount - 1);
        const ImVec2 touch(static_cast<float>(x), static_cast<float>(y));
        const float scale = GetHudScale(g_lastDisplaySize);

        if (!g_largeMapOpen)
        {
            const auto viewport = g_imperioViewport.obter(g_lastDisplaySize.x, g_lastDisplaySize.y, scale);
            const float radius = viewport.raio;
            const ImVec2 center(viewport.x, viewport.y);
            const float dx = touch.x - center.x;
            const float dy = touch.y - center.y;
            const bool insideMiniMap = dx * dx + dy * dy <= (radius + 10.0f * scale) * (radius + 10.0f * scale);

            const float guardPadding = 34.0f * scale;
            const ImVec2 guardMin(std::max(0.0f, center.x - radius - guardPadding),
                                  std::max(0.0f, center.y - radius - guardPadding));
            const ImVec2 guardMax(center.x + radius + guardPadding,
                                  center.y + radius + guardPadding);
            const float oldMin = std::max(0.0f, (26.0f - 34.0f) * scale);
            const float oldMax = (26.0f + 292.0f + 34.0f) * scale;
            const bool oldInvisibleRadar = touch.x >= oldMin && touch.x <= oldMax &&
                                           touch.y >= oldMin && touch.y <= oldMax;
            const bool insideRadarTouchGuard = oldInvisibleRadar ||
                    (touch.x >= guardMin.x && touch.x <= guardMax.x &&
                     touch.y >= guardMin.y && touch.y <= guardMax.y);

            if (type == 2 && insideRadarTouchGuard)
            {
                g_miniMapTouchActive = true;
                if (insideMiniMap && g_imperioRadarVisivel.load())
                {
                    SetLargeMapOpenState(true);
                    ResetLargeMapTouches();
                    g_largeMapTouchDown[pointer] = true;
                    g_largeMapTouchPosition[pointer] = touch;
                    g_largeMapTouchStart[pointer] = touch;
                    g_largeMapTouchMoved[pointer] = false;
                    g_ignoreMapOpenTouchRelease = true;
                    g_largeMapZoom = 1.0f;
                    CenterLargeMapOnPlayer();
                }
                return true;
            }

            if (g_miniMapTouchActive)
            {
                if (type == 1) g_miniMapTouchActive = false;
                return true;
            }
            return false;
        }

        const MapControlsRects ctrl = GetMapControlsRects(g_lastDisplaySize, scale);
        const bool insideClose = InsideRect(touch, ctrl.closeStart, ctrl.closeEnd);
        const bool insideClear = g_destinationActive && InsideRect(touch, ctrl.clearStart, ctrl.clearEnd);
        const bool insideZoomIn = InsideCircle(touch, ctrl.zoomInCenter, ctrl.circleBtnRadius * 1.15f);
        const bool insideZoomOut = InsideCircle(touch, ctrl.zoomOutCenter, ctrl.circleBtnRadius * 1.15f);
        const bool insideRecenter = InsideCircle(touch, ctrl.recenterCenter, ctrl.circleBtnRadius * 1.15f);
        const bool insideAnyControl = insideClose || insideClear || insideZoomIn || insideZoomOut || insideRecenter;

        if (type == 1)
        {
            const bool wasTap = g_largeMapTouchDown[pointer] && !g_largeMapTouchMoved[pointer] && !g_largeMapPinching;
            g_largeMapTouchDown[pointer] = false;
            g_largeMapTouchMoved[pointer] = false;

            if (g_ignoreMapOpenTouchRelease)
            {
                g_ignoreMapOpenTouchRelease = false;
                return true;
            }

            // Toque curto no mapa: marca o destino e calcula a rota GPS pelas estradas
            if (wasTap && !insideAnyControl)
            {
                const float mapSize = GetLargeMapLayerSize(g_lastDisplaySize);
                const ImVec2 mapStart(g_lastDisplaySize.x * 0.5f - g_largeMapCenterUv.x * mapSize,
                                      g_lastDisplaySize.y * 0.5f - g_largeMapCenterUv.y * mapSize);
                const float uvX = std::clamp((touch.x - mapStart.x) / mapSize, 0.01f, 0.99f);
                const float uvY = std::clamp((touch.y - mapStart.y) / mapSize, 0.01f, 0.99f);
                g_destinationActive = true;
                g_destinationUv = ImVec2(uvX, uvY);
                StartRoadRouteCalculationForDestination();
            }

            float remainingPinchDistance = 0.0f;
            if (!GetLargeMapPinchDistance(remainingPinchDistance))
            {
                g_largeMapPinching = false;
                g_largeMapPinchDistance = 0.0f;
                g_largeMapDragging = false;
            }
            return true;
        }

        g_largeMapTouchDown[pointer] = true;
        g_largeMapTouchPosition[pointer] = touch;
        if (type == 2)
        {
            g_largeMapTouchStart[pointer] = touch;
            g_largeMapTouchMoved[pointer] = false;

            if (insideClose)
            {
                SetLargeMapOpenState(false);
                g_miniMapTouchActive = false;
                ResetLargeMapTouches();
                return true;
            }
            if (insideClear)
            {
                ClearActiveDestination();
                return true;
            }
            if (insideZoomIn)
            {
                g_largeMapZoom = std::clamp(g_largeMapZoom * 1.35f, 0.55f, 6.0f);
                ClampLargeMapCenter(g_lastDisplaySize);
                return true;
            }
            if (insideZoomOut)
            {
                g_largeMapZoom = std::clamp(g_largeMapZoom / 1.35f, 0.55f, 6.0f);
                ClampLargeMapCenter(g_lastDisplaySize);
                return true;
            }
            if (insideRecenter)
            {
                CenterLargeMapOnPlayer();
                return true;
            }
        }

        float pinchDistance = 0.0f;
        if (GetLargeMapPinchDistance(pinchDistance))
        {
            g_largeMapTouchMoved.fill(true);
            if (!g_largeMapPinching)
            {
                g_largeMapPinching = true;
                g_largeMapPinchDistance = pinchDistance;
                g_largeMapDragging = false;
            }
            else if (type == 3 && g_largeMapPinchDistance > 0.0f)
            {
                const float factor = pinchDistance / g_largeMapPinchDistance;
                g_largeMapZoom = std::clamp(g_largeMapZoom * factor, 0.55f, 6.0f);
                g_largeMapPinchDistance = pinchDistance;
                ClampLargeMapCenter(g_lastDisplaySize);
            }
            return true;
        }

        g_largeMapPinching = false;
        g_largeMapPinchDistance = 0.0f;
        if (type == 2)
        {
            g_largeMapDragging = true;
            g_largeMapLastTouch = touch;
            return true;
        }

        if (type == 3)
        {
            if (!g_largeMapDragging)
            {
                g_largeMapDragging = true;
                g_largeMapLastTouch = touch;
                return true;
            }

            const ImVec2 delta(touch.x - g_largeMapLastTouch.x, touch.y - g_largeMapLastTouch.y);
            const ImVec2 total(touch.x - g_largeMapTouchStart[pointer].x, touch.y - g_largeMapTouchStart[pointer].y);
            const float tapThreshold = 12.0f * scale;
            if (total.x * total.x + total.y * total.y > tapThreshold * tapThreshold)
                g_largeMapTouchMoved[pointer] = true;

            const float mapSize = GetLargeMapLayerSize(g_lastDisplaySize);
            g_largeMapCenterUv.x -= delta.x / mapSize;
            g_largeMapCenterUv.y -= delta.y / mapSize;
            g_largeMapLastTouch = touch;
            ClampLargeMapCenter(g_lastDisplaySize);
            return true;
        }

        return true;
    }
}
