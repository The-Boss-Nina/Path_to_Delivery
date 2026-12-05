#include "Vehicle.h"
#include "GameObject.h"
#include "SpriteRenderer.h"
#include "Animator.h"
#include "State.h"
#include "Game.h"
#include "Timer.h"
#include "Camera.h"
#include <algorithm>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

Vehicle* Vehicle::player = nullptr;
std::vector<Vehicle*> Vehicle::allVehicles;

namespace {
bool Overlaps(const Rect& a, const Rect& b) {
    return a.x < b.x + b.w && b.x < a.x + a.w &&
           a.y < b.y + b.h && b.y < a.y + a.h;
}
}  // namespace

Vehicle::Vehicle(GameObject& associated, std::string sprite, bool isPlayer, int frameCountW, int frameCountH)
    : Component(associated),
      spritePath(sprite),
      spriteFrameCountW(frameCountW),
      spriteFrameCountH(frameCountH),
      currentSpeed(0.0f),
      maxSpeed(300.0f),
      maxReverseSpeed(120.0f),
      acceleration(200.0f),
      brakeForce(350.0f),
      friction(80.0f),
      turnSpeed(120.0f),
      angleDeg(0.0f),
      inputAccel(false), inputBrake(false),
      inputLeft(false), inputRight(false),
      hp(100), isPlayer(isPlayer), carryingPackage(false) {

    SpriteRenderer* sr = new SpriteRenderer(associated, spritePath, spriteFrameCountW, spriteFrameCountH);
    sr->SetFrame(0);
    associated.AddComponent(sr);

    if (Vehicle::player == nullptr && isPlayer) {
        Vehicle::player = this;
    }
    if (isPlayer) {
        brakeSound.Open("recursos/sound/FREIO.wav");
    }

    allVehicles.push_back(this);
}

Vehicle::~Vehicle() {
    allVehicles.erase(std::remove(allVehicles.begin(), allVehicles.end(), this),
                      allVehicles.end());
    if (player == this) player = nullptr;
}

void Vehicle::Start() {
}

void Vehicle::Update(float dt) {
    deathTimer.Update(dt);
    hitTimer.Update(dt);

    // Reseta inputs do frame
    inputAccel = inputBrake = inputLeft = inputRight = false;

    // Lê comandos acumulados neste frame
    while (!taskQueue.empty()) {
        Command cmd = taskQueue.front();
        taskQueue.pop();
        switch (cmd.type) {
            case Command::ACCELERATE:  inputAccel  = true; break;
            case Command::BRAKE:       inputBrake  = true; break;
            case Command::TURN_LEFT:   inputLeft   = true; break;
            case Command::TURN_RIGHT:  inputRight  = true; break;
            default: break;
        }
    }

    // ── Aceleração / frenagem / fricção ──────────────────────────────────
    if (inputAccel) {
        currentSpeed += acceleration * dt;
        if (engineSound.IsPlaying() == false) {
            engineSound.Play(-1); // Loop do som do motor
        }
    } else if (inputBrake) {
        // Freia se estiver andando para frente; caso contrário, engrena ré
        engineSound.Stop();
        if (currentSpeed > 0.0f) {
            if(brakeSound.IsPlaying() == false) {
                brakeSound.Play();
            }
            currentSpeed -= brakeForce * dt;
            if (currentSpeed < 0.0f) currentSpeed = 0.0f;
        } else {
            brakeSound.Stop();
            currentSpeed -= acceleration * dt; // acumula ré
        }
    } else {
        // Fricção natural
        if (currentSpeed > 0.0f) {
            currentSpeed -= friction * dt;
            if (currentSpeed < 0.0f) currentSpeed = 0.0f;
            engineSound.Stop();
        } else if (currentSpeed < 0.0f) {
            currentSpeed += friction * dt;
            if (currentSpeed > 0.0f) currentSpeed = 0.0f;
        }
    }

    // Clamp velocidade
    if (currentSpeed > maxSpeed)         currentSpeed = maxSpeed;
    if (currentSpeed < -maxReverseSpeed) currentSpeed = -maxReverseSpeed;

    // ── Giro (só quando o carro está em movimento) ────────────────────────
    float speedRatio = std::abs(currentSpeed) / maxSpeed; // 0..1
    float effectiveTurn = turnSpeed * speedRatio * dt;

    State& state = Game::GetInstance().GetState();

    float newAngle = angleDeg;
    if (std::abs(currentSpeed) > 5.0f) {
        // Invertido na ré: virar à esquerda em ré vai para o outro lado
        float dir = (currentSpeed >= 0.0f) ? 1.0f : -1.0f;
        if (inputLeft)  newAngle -= effectiveTurn * dir;
        if (inputRight) newAngle += effectiveTurn * dir;
    }

    // Mantém ângulo em [0, 360)
    while (newAngle <   0.0f) newAngle += 360.0f;
    while (newAngle >= 360.0f) newAngle -= 360.0f;

    // A hitbox muda de forma ao girar; não deixa o giro enfiar o veículo
    // dentro de um prédio (senão ele ficaria preso sem conseguir se mover).
    const Rect currentHitbox = HitboxAt(associated.box, angleDeg);
    const Rect rotatedHitbox = HitboxAt(associated.box, newAngle);
    if ((!hasHitbox ||
         !state.IsCollidingWithTileMap(rotatedHitbox) ||
         state.IsCollidingWithTileMap(currentHitbox)) &&
        !HitsOtherVehicle(rotatedHitbox, currentHitbox)) {
        angleDeg = newAngle;
    }

    // Espelha o ângulo do GameObject para o SpriteRenderer rotacionar corretamente
    associated.angleDeg = angleDeg;

    // ── Movimento com colisão separada por eixo ──────────────────────────
    float rad = angleDeg * (float)M_PI / 180.0f;
    Vec2 forward(std::sin(rad), -std::cos(rad));

    float dx = forward.x * currentSpeed * dt;
    float dy = forward.y * currentSpeed * dt;

    // Testa eixo X
    Rect nextX = associated.box;
    nextX.x += dx;
    if (HitsOtherVehicle(HitboxAt(nextX, angleDeg), HitboxAt(associated.box, angleDeg))) {
        OnVehicleCrash();
    } else if (!state.IsCollidingWithTileMap(HitboxAt(nextX, angleDeg))) {
        associated.box.x += dx;
    } else {
        if (currentSpeed > 200.0f) {
            Damage(10); // Dano ao bater em um obstáculo
        }
        else{
            Damage(5); // Dano ao bater em um obstáculo
        }
        currentSpeed *= -0.3f;
    }

    // Testa eixo Y
    Rect nextY = associated.box;
    nextY.y += dy;
    if (HitsOtherVehicle(HitboxAt(nextY, angleDeg), HitboxAt(associated.box, angleDeg))) {
        OnVehicleCrash();
    } else if (!state.IsCollidingWithTileMap(HitboxAt(nextY, angleDeg))) {
        associated.box.y += dy;
    } else if (hitTimer.Get() > 0.5f) {
        if (currentSpeed > 200.0f) {
            Damage(10); // Dano ao bater em um obstáculo
        }
        else{
            Damage(5); // Dano ao bater em um obstáculo
        }
        currentSpeed *= -0.3f;
        hitTimer.Restart();
    }

    // setar posição da animação
    SpriteRenderer* sr = associated.GetComponent<SpriteRenderer>();
    if (sr) {
        float normalizedAngle = fmod(angleDeg, 360.0f);
        if (normalizedAngle < 0) {
            normalizedAngle += 360.0f;
        }

        sr -> renderRotation = angleDeg; // Para renderização rotacionada

        // Define quantas direções sua spritesheet possui
        const int numDirections = 8; 
        const float sliceSize = 360.0f / numDirections; // 45 graus

        // Cada Frame 0 cubra de 337.5° até 22.5°
        float shiftedAngle = normalizedAngle + (sliceSize / 2.0f);
        
        // Calcula o frame com divisão inteira e aplica o 'resto' para o caso de passar de 360
        int frame = static_cast<int>(shiftedAngle / sliceSize) % numDirections;

        // Mapeamento para a spritesheet
        int isometricFrames[8] = {5, 7, 4, 2, 0, 1, 3, 6};
        int spriteFrame = isometricFrames[frame];

        // As spritesheets novas possuem duas versões do veículo:
        // frames 0..7  = sem encomenda;
        // frames 8..15 = com mochila/carga após a coleta.
        if (carryingPackage && spriteFrameCountW * spriteFrameCountH >= 16) {
            spriteFrame += 8;
        }

        sr->SetFrame(spriteFrame);
    }
}

void Vehicle::Render() {}

void Vehicle::SetHitbox(float w, float h, float offsetX, float offsetY) {
    hasHitbox = true;
    hitboxW = w;
    hitboxH = h;
    hitboxOffsetX = offsetX;
    hitboxOffsetY = offsetY;
}

Rect Vehicle::HitboxAt(const Rect& box, float angle) const {
    if (!hasHitbox) return box;

    // O SDL gira o sprite em torno do centro do frame, no sentido horário
    // (y para baixo). Gira o deslocamento do centro e calcula a caixa
    // alinhada aos eixos que envolve o retângulo rotacionado.
    float rad = angle * (float)M_PI / 180.0f;
    float c = std::cos(rad);
    float s = std::sin(rad);

    Vec2 frameCenter = box.Center();
    float cx = frameCenter.x + hitboxOffsetX * c - hitboxOffsetY * s;
    float cy = frameCenter.y + hitboxOffsetX * s + hitboxOffsetY * c;

    float w = std::abs(hitboxW * c) + std::abs(hitboxH * s);
    float h = std::abs(hitboxW * s) + std::abs(hitboxH * c);

    return Rect(cx - w / 2.0f, cy - h / 2.0f, w, h);
}

void Vehicle::Issue(Command task) {
    taskQueue.push(task);
}

Vehicle::Command::Command(CommandType type, float x, float y)
    : type(type), pos(x, y) {}

void Vehicle::NotifyCollision(GameObject& other) {
    (void)other;
}

bool Vehicle::HitsOtherVehicle(const Rect& next, const Rect& current) const {
    for (Vehicle* other : allVehicles) {
        if (other == this) continue;
        // Só jogador x NPC colidem.
        if (isPlayer == other->isPlayer) continue;
        if (other->associated.IsDead()) continue;

        const Rect otherBox = other->GetHitbox();
        if (!Overlaps(next, otherBox)) continue;

        // Já estavam sobrepostos: deixa passar se o movimento os afasta.
        if (Overlaps(current, otherBox)) {
            const Vec2 c = otherBox.Center();
            if (next.Center().Distance(c) > current.Center().Distance(c)) continue;
        }
        return true;
    }
    return false;
}

void Vehicle::OnVehicleCrash() {
    if (isPlayer) {
        if (hitTimer.Get() > 0.5f) {
            Damage(std::abs(currentSpeed) > 200.0f ? 10 : 5);
            hitTimer.Restart();
        }
        currentSpeed *= -0.3f;  // quica para trás, como ao bater em prédio
    } else {
        currentSpeed = 0.0f;    // NPC para e espera o caminho liberar
    }
}

void Vehicle::Damage(int damage) {
    if (!isPlayer) return;  // NPCs não perdem vida
    hp -= damage;
    if (hp <= 0) {
        hp = 0;
        if (isPlayer && player != nullptr) {
            Camera::Unfollow();
            engineSound.Stop();
            player = nullptr;
            deathTimer.Restart();
        }
        return;
    }
}