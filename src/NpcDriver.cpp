#include "NpcDriver.h"
#include "GameObject.h"
#include "TileMap.h"
#include "Vehicle.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace {
// Distância (px) do centro da rua até o meio da faixa, como fração do tile.
constexpr float kLaneOffsetFraction = 0.25f;
// Quão perto (px) do ponto-alvo o NPC precisa chegar para seguir ao próximo.
constexpr float kArriveRadius = 48.0f;
// Diferença de ângulo (graus) tolerada antes de virar.
constexpr float kSteerDeadZone = 4.0f;
// Distância segura (px, centro a centro) até o veículo da frente.
constexpr float kSafeDistance = 240.0f;
// Largura (px) do "corredor" à frente em que um veículo conta como obstáculo.
constexpr float kAheadHalfWidth = 80.0f;
// Depois de esperar isto (s), segue mesmo assim — evita travar para sempre.
constexpr float kMaxWait = 3.0f;
// Por quanto tempo (s) ignora o veículo da frente depois de esperar demais.
constexpr float kIgnoreDuration = 1.5f;

std::mt19937& Rng() {
    static std::mt19937 rng(std::random_device{}());
    return rng;
}
}  // namespace

NpcDriver::NpcDriver(GameObject& associated, TileMap* tileMap,
                     int targetTileX, int targetTileY, int dirX, int dirY)
    : Component(associated), tileMap(tileMap),
      targetTileX(targetTileX), targetTileY(targetTileY), dirX(dirX), dirY(dirY),
      waitTime(0.0f), ignoreTime(0.0f) {}

bool NpcDriver::IsStreet(TileMap* tileMap, int x, int y) {
    if (!tileMap) return false;
    if (x < 0 || x >= tileMap->GetWidth() || y < 0 || y >= tileMap->GetHeight()) return false;
    return tileMap->At(x, y, 0) >= 0 && !tileMap->IsTileBlocked(x, y);
}

Vec2 NpcDriver::LanePoint(TileMap* tileMap, int tileX, int tileY, int dirX, int dirY) {
    const float tw = static_cast<float>(tileMap->GetTileWidth());
    const float th = static_cast<float>(tileMap->GetTileHeight());
    const float cx = tileMap->GetX() + (tileX + 0.5f) * tw;
    const float cy = tileMap->GetY() + (tileY + 0.5f) * th;

    // Direita de (dirX, dirY) com y para baixo é (-dirY, dirX).
    return Vec2(cx - dirY * tw * kLaneOffsetFraction,
                cy + dirX * th * kLaneOffsetFraction);
}

float NpcDriver::AngleFor(float dirX, float dirY) {
    // O Vehicle anda para (sin a, -cos a).
    return std::atan2(dirX, -dirY) * 180.0f / static_cast<float>(M_PI);
}

void NpcDriver::ChooseNextTile() {
    // Chegou ao tile-alvo: escolhe para onde seguir. Não volta para trás,
    // a menos que seja uma rua sem saída (borda do mapa).
    static const int kDirs[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};

    std::vector<int> options;
    for (int i = 0; i < 4; ++i) {
        const int dx = kDirs[i][0];
        const int dy = kDirs[i][1];
        if (dx == -dirX && dy == -dirY) continue;
        if (IsStreet(tileMap, targetTileX + dx, targetTileY + dy)) options.push_back(i);
    }

    if (options.empty()) {
        dirX = -dirX;
        dirY = -dirY;
    } else {
        std::uniform_int_distribution<size_t> pick(0, options.size() - 1);
        const int chosen = options[pick(Rng())];
        dirX = kDirs[chosen][0];
        dirY = kDirs[chosen][1];
    }

    targetTileX += dirX;
    targetTileY += dirY;
}

bool NpcDriver::VehicleAhead(const Vehicle& self) const {
    const float rad = self.GetAngle() * static_cast<float>(M_PI) / 180.0f;
    const Vec2 forward(std::sin(rad), -std::cos(rad));
    const Vec2 pos = self.GetHitbox().Center();

    for (Vehicle* other : Vehicle::All()) {
        if (other == &self) continue;
        const Vec2 rel = other->GetHitbox().Center() - pos;
        const float ahead = rel.x * forward.x + rel.y * forward.y;
        const float side = rel.x * -forward.y + rel.y * forward.x;
        if (ahead > 0.0f && ahead < kSafeDistance && std::abs(side) < kAheadHalfWidth) {
            return true;
        }
    }
    return false;
}

void NpcDriver::Update(float dt) {

    Vehicle* v = associated.GetComponent<Vehicle>();
    if (!v || !tileMap) return;

    // Limita a velocidade a uma fração da velocidade máxima do jogador.
    if (Vehicle::player) {
        v->SetMaxSpeed(Vehicle::player->GetMaxSpeed() * kPlayerSpeedFraction);
    }

    const Vec2 pos = v->GetHitbox().Center();
    Vec2 target = LanePoint(tileMap, targetTileX, targetTileY, dirX, dirY);
    Vec2 toTarget = target - pos;

    // Chegou (ou já passou do ponto na direção em que anda): próximo tile.
    const bool passed = toTarget.x * dirX + toTarget.y * dirY < 0.0f;
    if (toTarget.Magnitude() < kArriveRadius || passed) {
        ChooseNextTile();
        target = LanePoint(tileMap, targetTileX, targetTileY, dirX, dirY);
        toTarget = target - pos;
    }

    // Vira na direção do alvo.
    float diff = AngleFor(toTarget.x, toTarget.y) - v->GetAngle();
    while (diff > 180.0f)   diff -= 360.0f;
    while (diff <= -180.0f) diff += 360.0f;

    if (diff > kSteerDeadZone) {
        v->Issue(Vehicle::Command(Vehicle::Command::TURN_RIGHT));
    } else if (diff < -kSteerDeadZone) {
        v->Issue(Vehicle::Command(Vehicle::Command::TURN_LEFT));
    }

    // Mantém distância segura do veículo da frente (NPC ou jogador).
    // Se esperou demais (dois NPCs travados um esperando o outro), segue por
    // um tempo ignorando o da frente, para destravar.
    if (waitTime >= kMaxWait) {
        waitTime = 0.0f;
        ignoreTime = kIgnoreDuration;
    }

    if (ignoreTime <= 0.0f && VehicleAhead(*v)) {
        waitTime += dt;
        // Só freia enquanto anda para frente; BRAKE parado engataria a ré.
        if (v->GetSpeed() > 0.0f) v->Issue(Vehicle::Command(Vehicle::Command::BRAKE));
    } else {
        ignoreTime = std::max(0.0f, ignoreTime - dt);
        waitTime = std::max(0.0f, waitTime - dt);
        v->Issue(Vehicle::Command(Vehicle::Command::ACCELERATE));
    }
}

void NpcDriver::Render() {}
