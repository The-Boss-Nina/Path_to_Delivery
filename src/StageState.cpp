#include "StageState.h"
#include "Camera.h"
#include "ConstructionHoarding.h"
#include "Delivery.h"
#include "Gps.h"
#include "Speedometer.h"
#include "HpMeter.h"
#include "DeliveryPlayer.h"
#include "Game.h"
#include "GameObject.h"
#include "GameOverState.h"
#include "InputManager.h"
#include "SpriteRenderer.h"
#include "Text.h"
#include "TileMap.h"
#include "TileSet.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>
#include "Vehicle.h"
#include "VictoryState.h"
#include "Music.h"
#include "NpcDriver.h"

int SetDeliveryGoalBasedOnDifficulty() {
    int deliveryGoal = 0;

    if (Game::GetInstance().dificulty == 1) {
        deliveryGoal = 2;
    } else if (Game::GetInstance().dificulty == 2) {
        deliveryGoal = 3;
    } else if (Game::GetInstance().dificulty == 3) {
        deliveryGoal = 5;
    } else {
        deliveryGoal = 5; // Default case
    }

    return deliveryGoal;
}

namespace {
    constexpr float kGameDuration = 300.0f;  // 5 minutos

    std::string FormatTime(float seconds) {
        int total = static_cast<int>(std::ceil(seconds));
        if (total < 0) total = 0;
        int minutes = total / 60;
        int secs = total % 60;
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%d:%02d", minutes, secs);
        return std::string(buf);
    }
}

StageState::StageState(VehicleType selectedVehicle)
    : State(), selectedVehicle(selectedVehicle), tileSet(nullptr), backgroundMusic(), tileMap(nullptr),
      delivery(nullptr), timeText(nullptr), goalText(nullptr), deliveryCountText(nullptr), endBannerText(nullptr),
      endBannerObj(nullptr),
      timeRemaining(kGameDuration), gameEnded(false), lastDisplayedSeconds(-1), lastDisplayedCount(-1),
      deliveryGoal(SetDeliveryGoalBasedOnDifficulty()) {}

StageState::~StageState() {
    tileSet = nullptr;
}

static GameObject* CreateSpriteObject(State& state,
                                      const std::string& file,
                                      float x,
                                      float y,
                                      int frameCountW = 1,
                                      int frameCountH = 1,
                                      int frame = 0,
                                      float scaleX = 1.0f,
                                      float scaleY = 1.0f) {
    GameObject* object = new GameObject();
    SpriteRenderer* sr = new SpriteRenderer(*object, file, frameCountW, frameCountH);
    sr->SetFrame(frame);
    sr->SetScale(scaleX, scaleY);
    object->AddComponent(sr);
    object->box.x = x;
    object->box.y = y;
    state.AddObject(object);
    return object;
}

// Cria veículos NPC em tiles de rua aleatórios, longe do ponto de partida
// do jogador. Eles andam sozinhos (ver NpcDriver) e colidem com o jogador.
static void SpawnNpcVehicles(State& state, TileMap* tileMap, int count,
                             int playerTileX, int playerTileY) {
    struct NpcModel {
        const char* sprite;
        int frameCountW, frameCountH;
        float hitW, hitH, hitOffsetX, hitOffsetY;  // mesmas hitboxes do DeliveryPlayer
    };
    static const NpcModel kModels[] = {
        {"recursos/img/uno_luz.png",               4, 4, 50.0f,  82.0f, 0.0f, 62.0f},
        {"recursos/img/V3vezpa.png",               4, 3, 32.0f,  52.0f, 0.0f,  0.0f},
        {"recursos/img/harley_luz.png",            4, 4, 20.0f,  56.0f, 0.0f, 31.0f},
        {"recursos/img/V3_mustang0008-sheet.png", 10, 1, 70.0f, 122.0f, 0.0f,  0.0f},
    };
    static const int kDirs[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    constexpr int kMinTilesFromPlayer = 4;
    constexpr int kMinTilesBetweenNpcs = 2;  // espaçamento mínimo ao nascer

    std::vector<std::pair<int, int>> streetTiles;
    for (int y = 0; y < tileMap->GetHeight(); ++y) {
        for (int x = 0; x < tileMap->GetWidth(); ++x) {
            if (!NpcDriver::IsStreet(tileMap, x, y)) continue;
            if (std::abs(x - playerTileX) + std::abs(y - playerTileY) < kMinTilesFromPlayer) continue;
            streetTiles.emplace_back(x, y);
        }
    }

    std::mt19937 rng(std::random_device{}());
    std::shuffle(streetTiles.begin(), streetTiles.end(), rng);

    std::vector<std::pair<int, int>> used;
    int spawned = 0;
    for (size_t i = 0; i < streetTiles.size() && spawned < count; ++i) {
        const int tx = streetTiles[i].first;
        const int ty = streetTiles[i].second;

        bool tooClose = false;
        for (const auto& u : used) {
            if (std::abs(tx - u.first) + std::abs(ty - u.second) < kMinTilesBetweenNpcs) {
                tooClose = true;
                break;
            }
        }
        if (tooClose) continue;

        std::vector<int> dirs;
        for (int d = 0; d < 4; ++d) {
            if (NpcDriver::IsStreet(tileMap, tx + kDirs[d][0], ty + kDirs[d][1])) dirs.push_back(d);
        }
        if (dirs.empty()) continue;
        const int d = dirs[std::uniform_int_distribution<size_t>(0, dirs.size() - 1)(rng)];
        const int dx = kDirs[d][0];
        const int dy = kDirs[d][1];

        const NpcModel& model = kModels[spawned % (sizeof(kModels) / sizeof(kModels[0]))];

        GameObject* npc = new GameObject();
        Vehicle* vehicle = new Vehicle(*npc, model.sprite, false, model.frameCountW, model.frameCountH);
        vehicle->SetHitbox(model.hitW, model.hitH, model.hitOffsetX, model.hitOffsetY);
        vehicle->SetAcceleration(100.0f);
        vehicle->SetTurnSpeed(180.0f);
        vehicle->SetAngle(NpcDriver::AngleFor(static_cast<float>(dx), static_cast<float>(dy)));
        npc->AddComponent(vehicle);
        npc->AddComponent(new NpcDriver(*npc, tileMap, tx + dx, ty + dy, dx, dy));

        const Vec2 spawn = NpcDriver::LanePoint(tileMap, tx, ty, dx, dy);
        npc->box.x = spawn.x - npc->box.w / 2.0f;
        npc->box.y = spawn.y - npc->box.h / 2.0f;
        state.AddObject(npc);
        used.emplace_back(tx, ty);
        ++spawned;
    }
}

// Varre a camada de colisão (camada 1) do TileMap e agrupa os quarteirões marcados com o tile 12 (ver cidade2.txt)
void StageState::PlaceStreetEndBarriers() {
    // recursos/img/barreira_transito_1sheet.png: 2x2 quadros de 128x128.
    // Quadro 0 = barreira de frente (fecha rua vertical), quadro 2 = de lado
    // (fecha rua horizontal). Centro do desenho dentro de cada quadro:
    constexpr int kFrameFront = 0;
    constexpr int kFrameSide = 2;
    const Vec2 kFrontCenter(63.5f, 66.5f);
    const Vec2 kSideCenter(63.5f, 62.0f);
    constexpr float kScale = 2.0f;
    constexpr int kPerStreet = 5;        // barreiras lado a lado em cada ponta
    constexpr float kInset = 48.0f;      // distância (px) da ponta da rua
    constexpr float kHalfDepth = 30.0f;  // meia espessura da barreira (px)

    if (!tileMap) return;
    const float tw = static_cast<float>(tileMap->GetTileWidth());
    const float th = static_cast<float>(tileMap->GetTileHeight());

    auto place = [&](int frame, const Vec2& center, float cx, float cy) {
        CreateSpriteObject(*this, "recursos/img/barreira_transito_1sheet.png",
                           cx - center.x * kScale, cy - center.y * kScale,
                           2, 2, frame, kScale, kScale);
    };

    static const int kDirs[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    for (int ty = 0; ty < tileMap->GetHeight(); ++ty) {
        for (int tx = 0; tx < tileMap->GetWidth(); ++tx) {
            if (!NpcDriver::IsStreet(tileMap, tx, ty)) continue;

            for (const auto& d : kDirs) {
                // Ponta de rua: segue na direção oposta, mas não nesta.
                if (NpcDriver::IsStreet(tileMap, tx + d[0], ty + d[1]) ||
                    !NpcDriver::IsStreet(tileMap, tx - d[0], ty - d[1])) continue;

                const float x0 = tileMap->GetX() + tx * tw;
                const float y0 = tileMap->GetY() + ty * th;

                if (d[1] != 0) {
                    // Rua vertical terminando em cima (d = 0,-1) ou embaixo (0,1).
                    const float lineY = d[1] < 0 ? y0 + kInset : y0 + th - kInset;
                    for (int i = 0; i < kPerStreet; ++i) {
                        place(kFrameFront, kFrontCenter, x0 + (i + 0.5f) * tw / kPerStreet, lineY);
                    }
                    const float top = d[1] < 0 ? y0 : lineY - kHalfDepth;
                    barrierBlockers.emplace_back(x0, top, tw, kInset + kHalfDepth);
                } else {
                    // Rua horizontal terminando à esquerda (-1,0) ou à direita (1,0).
                    const float lineX = d[0] < 0 ? x0 + kInset : x0 + tw - kInset;
                    for (int i = 0; i < kPerStreet; ++i) {
                        place(kFrameSide, kSideCenter, lineX, y0 + (i + 0.5f) * th / kPerStreet);
                    }
                    const float left = d[0] < 0 ? x0 : lineX - kHalfDepth;
                    barrierBlockers.emplace_back(left, y0, kInset + kHalfDepth, th);
                }
            }
        }
    }
}

static std::vector<Rect> FindBuildingBlocks(TileMap* tileMap) {
    std::vector<Rect> blocks;
    if (!tileMap) return blocks;

    int width = tileMap->GetWidth();
    int height = tileMap->GetHeight();
    std::vector<std::vector<bool>> visited(height, std::vector<bool>(width, false));
    const int dx[4] = {1, -1, 0, 0};
    const int dy[4] = {0, 0, 1, -1};

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (visited[y][x] || tileMap->At(x, y, 1) != 12) continue;

            std::vector<std::pair<int, int>> stack{{x, y}};
            visited[y][x] = true;
            int minX = x, maxX = x, minY = y, maxY = y;

            while (!stack.empty()) {
                auto [cx, cy] = stack.back();
                stack.pop_back();
                minX = std::min(minX, cx);
                maxX = std::max(maxX, cx);
                minY = std::min(minY, cy);
                maxY = std::max(maxY, cy);

                for (int d = 0; d < 4; ++d) {
                    int nx = cx + dx[d];
                    int ny = cy + dy[d];
                    if (nx >= 0 && nx < width && ny >= 0 && ny < height &&
                        !visited[ny][nx] && tileMap->At(nx, ny, 1) == 12) {
                        visited[ny][nx] = true;
                        stack.push_back({nx, ny});
                    }
                }
            }

            blocks.emplace_back(
                static_cast<float>(minX * tileMap->GetTileWidth()),
                static_cast<float>(minY * tileMap->GetTileHeight()),
                static_cast<float>((maxX - minX + 1) * tileMap->GetTileWidth()),
                static_cast<float>((maxY - minY + 1) * tileMap->GetTileHeight()));
        }
    }

    return blocks;
}

// Estende a área de um quarteirão (em px) até a borda da rua mais próxima em
// cada lado, para os prédios ficarem colados na rua em vez de flutuarem no
// meio do terreno vazio. Só estende até maxTiles tiles; se não achar rua
// nesse alcance, mantém a borda original do quarteirão naquele lado.
static Rect ExpandBlockTowardStreets(TileMap* tileMap, const Rect& block, int maxTiles, float streetGap) {
    const int tw = tileMap->GetTileWidth();
    const int th = tileMap->GetTileHeight();
    const int width = tileMap->GetWidth();
    const int height = tileMap->GetHeight();

    const int tx0 = static_cast<int>(block.x) / tw;
    const int ty0 = static_cast<int>(block.y) / th;
    const int tx1 = static_cast<int>(block.x + block.w) / tw - 1;
    const int ty1 = static_cast<int>(block.y + block.h) / th - 1;
    const int midX = (tx0 + tx1) / 2;
    const int midY = (ty0 + ty1) / 2;

    auto isRoad = [&](int x, int y) {
        return x >= 0 && x < width && y >= 0 && y < height && tileMap->At(x, y, 0) != -1;
    };

    float left = block.x;
    float right = block.x + block.w;
    float top = block.y;
    float bottom = block.y + block.h;

    for (int d = 1; d <= maxTiles; ++d) {
        if (isRoad(tx0 - d, midY)) { left = (tx0 - d + 1) * tw + streetGap; break; }
    }
    for (int d = 1; d <= maxTiles; ++d) {
        if (isRoad(tx1 + d, midY)) { right = (tx1 + d) * tw - streetGap; break; }
    }
    for (int d = 1; d <= maxTiles; ++d) {
        if (isRoad(midX, ty0 - d)) { top = (ty0 - d + 1) * th + streetGap; break; }
    }
    for (int d = 1; d <= maxTiles; ++d) {
        if (isRoad(midX, ty1 + d)) { bottom = (ty1 + d) * th - streetGap; break; }
    }

    return Rect(left, top, right - left, bottom - top);
}

void StageState::Start() {
    if (started) return;

    LoadAssets();
    StartArray();
    started = true;
}

void StageState::LoadAssets() {
    Camera::pos = Vec2(0.0f, 0.0f);
    Camera::Unfollow();

    // Sem imagem de fundo: o cinza claro do SDL_RenderClear (Game.cpp)
    // aparece entre as ruas e funciona como calçada dos prédios.

    // Mapa da primeira fase usando o tileset de ruas do Path to Delivery.
    GameObject* mapObject = new GameObject();
    tileSet = new TileSet(512, 512, "recursos/img/v2RuasSpritesheet.png", 512, 512);
    tileMap = new TileMap(*mapObject, "recursos/map/cidade2.txt", tileSet);
    mapObject->AddComponent(tileMap);
    mapObject->box.x = 0;
    mapObject->box.y = 0;
    AddObject(mapObject);

    const float mapWidthPx = static_cast<float>(tileMap->GetWidth() * tileMap->GetTileWidth());
    const float mapHeightPx = static_cast<float>(tileMap->GetHeight() * tileMap->GetTileHeight());
    Camera::SetBounds(mapWidthPx, mapHeightPx);

    // O cenário e o spawn do jogador abaixo foram posicionados quando o
    // tileset renderizava a 128px/tile. Escalamos essas coordenadas pelo
    // tamanho real do tile configurado acima, para continuarem alinhadas
    // com as ruas independente do tamanho do tile usado.
    const float kLegacyTileSize = 128.0f;
    const float worldScale = static_cast<float>(tileMap->GetTileWidth()) / kLegacyTileSize;


    const char* buildingSprites[] = {
        "recursos/img/predio2andaresV1.png",
        "recursos/img/predio4andaresV1.png"
    };
    const float buildingSourceWidth = 512.0f;
    const float buildingSourceHeight = 256.0f;
    const float buildingScale = 1.8f;  // 1.5x o tamanho anterior (1.2)
    const float buildingW = buildingSourceWidth * buildingScale;
    const float buildingH = buildingSourceHeight * buildingScale;
    const int maxStreetSearchTiles = 2;  // até quantos tiles procurar a rua
    const float streetGap = 0.0f;        // folga (px) entre o prédio e a rua
    std::mt19937 buildingRng(std::random_device{}());
    std::uniform_int_distribution<int> pickBuildingSprite(0, 1);
    std::vector<Rect> buildingBlocks = FindBuildingBlocks(tileMap);
    for (size_t i = 0; i < buildingBlocks.size(); ++i) {
        const Rect area = ExpandBlockTowardStreets(tileMap, buildingBlocks[i],
                                                   maxStreetSearchTiles, streetGap);

        // Distribui os prédios de forma que o primeiro e o último de cada
        // linha/coluna encostem nas bordas da área (ou seja, na rua).
        const int cols = std::max(1, static_cast<int>(std::lround(area.w / buildingW)));
        const int rows = std::max(1, static_cast<int>(std::lround(area.h / buildingH)));
        const float stepX = cols > 1 ? (area.w - buildingW) / (cols - 1) : 0.0f;
        const float stepY = rows > 1 ? (area.h - buildingH) / (rows - 1) : 0.0f;
        const float startX = cols > 1 ? area.x : area.x + (area.w - buildingW) / 2.0f;
        const float startY = rows > 1 ? area.y : area.y + (area.h - buildingH) / 2.0f;

        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                const char* sprite = buildingSprites[pickBuildingSprite(buildingRng)];
                CreateSpriteObject(*this, sprite, startX + c * stepX, startY + r * stepY,
                                   1, 1, 0, buildingScale, buildingScale);
            }
        }
    }

    // Tapume de construção em volta dos terrenos vazios das extremidades.
    GameObject* hoardingObj = new GameObject();
    hoardingObj->AddComponent(new ConstructionHoarding(*hoardingObj, tileMap));
    AddObject(hoardingObj);

    // Barreiras de trânsito onde as ruas terminam.
    PlaceStreetEndBarriers();

    // Elementos de cenário.
    CreateSpriteObject(*this, "recursos/img/farol.png", 760 * worldScale, 470 * worldScale);
    CreateSpriteObject(*this, "recursos/img/farol.png", 1780 * worldScale, 1230 * worldScale);
    CreateSpriteObject(*this, "recursos/img/bloqueio.png", 2450 * worldScale, 720 * worldScale, 9, 1, 0);
    CreateSpriteObject(*this, "recursos/img/bloqueio.png", 650 * worldScale, 1750 * worldScale, 9, 1, 4);

    // Veículos NPC andando pelas ruas (substituem os veículos estáticos).
    const float playerSpawnX = 780.0f * worldScale;
    const float playerSpawnY = 1180.0f * worldScale;
    SpawnNpcVehicles(*this, tileMap, 45,
                     static_cast<int>(playerSpawnX / tileMap->GetTileWidth()),
                     static_cast<int>(playerSpawnY / tileMap->GetTileHeight()));

    // Jogador principal: o sprite depende da escolha feita na tela anterior.
    std::string playerSpritePath = "recursos/img/harley_final_entrega.png";
    int playerFrameCountW = 4;
    int playerFrameCountH = 4;

    if (selectedVehicle == VehicleType::VESPA) {
        playerSpritePath = "recursos/img/V3vezpa.png";
        playerFrameCountW = 4;
        playerFrameCountH = 3;
    } else if (selectedVehicle == VehicleType::UNO) {
        playerSpritePath = "recursos/img/uno_luz.png";
        playerFrameCountW = 4;
        playerFrameCountH = 4;
    } else if (selectedVehicle == VehicleType::HARLEY) {
        playerSpritePath = "recursos/img/harley_luz.png";
        playerFrameCountW = 4;
        playerFrameCountH = 4;
    } else if (selectedVehicle == VehicleType::MUSTANG) {
        playerSpritePath = "recursos/img/V3_mustang0008-sheet.png";
        playerFrameCountW = 10;
        playerFrameCountH = 1;
    }

    GameObject* player = new GameObject();
    player->AddComponent(new Vehicle(*player, playerSpritePath, true, playerFrameCountW, playerFrameCountH));
    player->AddComponent(new DeliveryPlayer(*player, selectedVehicle));
    player->box.x = playerSpawnX;
    player->box.y = playerSpawnY;
    AddObject(player);

    Camera::Follow(player);

    // Sistema de entregas
    GameObject* deliveryManager = new GameObject();
    delivery = new Delivery(*deliveryManager, *this, tileMap, player);
    deliveryManager->AddComponent(delivery);
    AddObject(deliveryManager);

    // Widget GPS — renderizado fixo no canto inferior esquerdo
    GameObject* gpsObj = new GameObject();
    SpriteRenderer* gpsSr = new SpriteRenderer(*gpsObj, "recursos/img/computador_bordo.png", 3, 3);
    gpsSr->SetCameraFollower(true);
    gpsSr->SetFrame(0);
    gpsObj->AddComponent(gpsSr);
    gpsObj->box.x = 10.0f;
    gpsObj->box.y = 720.0f - gpsObj->box.h - 10.0f;
    gpsObj->AddComponent(new Gps(*gpsObj, delivery));
    AddObject(gpsObj);

    // Widget do velocímetro — renderizado fixo no canto inferior direito.
    GameObject* speedoObj = new GameObject();
    SpriteRenderer* speedoSr = new SpriteRenderer(*speedoObj, "recursos/img/velocimetro.png", 5, 5);
    speedoSr->SetCameraFollower(true);
    speedoSr->SetFrame(0);
    speedoObj->AddComponent(speedoSr);
    speedoObj->box.x = 1280.0f - speedoObj->box.w - 10.0f;
    speedoObj->box.y = 720.0f - speedoObj->box.h - 10.0f;
    speedoObj->AddComponent(new Speedometer(*speedoObj, Vehicle::player));
    AddObject(speedoObj);

    // Widget de vida — renderizado fixo à esquerda do velocímetro.
    GameObject* hpObj = new GameObject();
    SpriteRenderer* hpSr = new SpriteRenderer(*hpObj, "recursos/img/marcador_vida_sheet.png", 5, 5);
    hpSr->SetCameraFollower(true);
    hpSr->SetFrame(0);
    hpObj->AddComponent(hpSr);
    hpObj->box.x = speedoObj->box.x - hpObj->box.w - 10.0f;
    hpObj->box.y = 720.0f - hpObj->box.h - 10.0f;
    hpObj->AddComponent(new HpMeter(*hpObj, Vehicle::player));
    AddObject(hpObj);

    // HUD de objetivo — canto superior esquerdo, uma linha embaixo da outra.
    SDL_Color hudWhite = { 255, 255, 255, 255 };
    const float kHudX = 10.0f;
    const float kHudLineHeight = 32.0f;

    GameObject* timeObj = new GameObject();
    timeText = new Text(*timeObj, "recursos/font/neodgm.ttf", 28, Text::BLENDED,
                        "Tempo Restante: " + FormatTime(timeRemaining), hudWhite);
    timeObj->AddComponent(timeText);
    timeObj->box.x = kHudX;
    timeObj->box.y = 10.0f;
    AddObject(timeObj);

    GameObject* goalObj = new GameObject();
    goalText = new Text(*goalObj, "recursos/font/neodgm.ttf", 28, Text::BLENDED,
                        "Objetivo: " + std::to_string(deliveryGoal), hudWhite);
    goalObj->AddComponent(goalText);
    goalObj->box.x = kHudX;
    goalObj->box.y = 10.0f + kHudLineHeight;
    AddObject(goalObj);

    GameObject* deliveryCountObj = new GameObject();
    deliveryCountText = new Text(*deliveryCountObj, "recursos/font/neodgm.ttf", 28, Text::BLENDED,
                                 "Numero Entregas: 0", hudWhite);
    deliveryCountObj->AddComponent(deliveryCountText);
    deliveryCountObj->box.x = kHudX;
    deliveryCountObj->box.y = 10.0f + 2 * kHudLineHeight;
    AddObject(deliveryCountObj);

    // Faixa de vitória/derrota — vazia (invisível) até o jogo terminar.
    endBannerObj = new GameObject();
    endBannerText = new Text(*endBannerObj, "recursos/font/neodgm.ttf", 48, Text::BLENDED, "", hudWhite);
    endBannerObj->AddComponent(endBannerText);
    endBannerObj->box.x = 0.0f;
    endBannerObj->box.y = 300.0f;
    AddObject(endBannerObj);

    backgroundMusic.Open("recursos/sound/FASE.mp3");
    backgroundMusic.Play(-1);
}

void StageState::Update(float dt) {
    InputManager& input = InputManager::GetInstance();

    if (input.QuitRequested() || input.KeyPress(ESCAPE_KEY)) {
        quitRequested = true;
        return;
    }

    if (gameEnded) return;

    timeRemaining -= dt;
    if (timeRemaining < 0.0f) timeRemaining = 0.0f;

    int deliveryCount = delivery ? delivery->deliveryCount : 0;

    if (deliveryCount >= deliveryGoal) {
        gameEnded = true;
        if (endBannerText && endBannerObj) {
            SDL_Color green = { 60, 220, 90, 255 };
            endBannerText->SetColor(green);
            endBannerText->SetText("Voce venceu! Todas as entregas concluidas.");
            endBannerObj->box.x = 640.0f - endBannerObj->box.w / 2.0f;
        }
        Game::GetInstance().Push(new VictoryState());
    } else if (timeRemaining <= 0.0f) {
        gameEnded = true;
        if (endBannerText && endBannerObj) {
            SDL_Color red = { 220, 60, 60, 255 };
            endBannerText->SetColor(red);
            endBannerText->SetText("Tempo esgotado! Voce perdeu.");
            endBannerObj->box.x = 640.0f - endBannerObj->box.w / 2.0f;
        }
        Game::GetInstance().Push(new GameOverState());
    } else if (Vehicle::player == nullptr) {
        gameEnded = true;
        if (endBannerText && endBannerObj) {
            SDL_Color red = { 220, 60, 60, 255 };
            endBannerText->SetColor(red);
            endBannerText->SetText("Seu veiculo foi destruido! Voce perdeu.");
            endBannerObj->box.x = 640.0f - endBannerObj->box.w / 2.0f;
        }
        Game::GetInstance().Push(new GameOverState());
    }

    int seconds = static_cast<int>(std::ceil(timeRemaining));
    if (seconds != lastDisplayedSeconds) {
        lastDisplayedSeconds = seconds;
        if (timeText) timeText->SetText("Tempo Restante: " + FormatTime(timeRemaining));
    }

    if (deliveryCount != lastDisplayedCount) {
        lastDisplayedCount = deliveryCount;
        if (deliveryCountText) deliveryCountText->SetText("Numero Entregas: " + std::to_string(deliveryCount));
    }

    Camera::Update(dt);
    UpdateArray(dt);
}

void StageState::Render() {
    RenderArray();
}

void StageState::Pause() {
    // Encerra tudo que toca em loop (música e som do motor/freio do
    // jogador) antes de ir para VictoryState/GameOverState — sem isso o
    // Game::Run() apenas pausa a StageState (ela continua viva, empilhada
    // por baixo), e os canais do Mix continuam tocando indefinidamente.
    backgroundMusic.Stop();

    if (Vehicle* vehicle = Vehicle::player) {
        vehicle->engineSound.Stop();
        vehicle->brakeSound.Stop();
        vehicle->crashSound.Stop();
    }
}

void StageState::Resume() {}

bool StageState::IsCollidingWithTileMap(const Rect& rect) {
    if (tileMap == nullptr) {
        return false;
    }

    int tileWidth = tileMap->GetTileWidth();
    int tileHeight = tileMap->GetTileHeight();
    int left = (int)std::floor((rect.x - tileMap->GetX()) / (float)tileWidth);
    int right = (int)std::floor((rect.x + rect.w - 1 - tileMap->GetX()) / (float)tileWidth);
    int top = (int)std::floor((rect.y - tileMap->GetY()) / (float)tileHeight);
    int bottom = (int)std::floor((rect.y + rect.h - 1 - tileMap->GetY()) / (float)tileHeight);

    for (int y = top; y <= bottom; y++) {
        for (int x = left; x <= right; x++) {
            if (tileMap->IsTileBlocked(x, y)) {
                return true;
            }
        }
    }

    // Barreiras nas pontas das ruas.
    for (const Rect& b : barrierBlockers) {
        if (rect.x < b.x + b.w && b.x < rect.x + rect.w &&
            rect.y < b.y + b.h && b.y < rect.y + rect.h) {
            return true;
        }
    }

    return false;
}