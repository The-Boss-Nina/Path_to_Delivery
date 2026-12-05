#ifndef VEHICLE_H
#define VEHICLE_H
 
#include "Component.h"
#include "GameObject.h"
#include "Vec2.h"
#include <queue>
#include <memory>
#include <string>
#include <vector>
#include "Timer.h"
#include "Sound.h"
 
class Vehicle : public Component {
    public:
        class Command {
            public:
                enum CommandType {ACCELERATE, BRAKE, TURN_LEFT, TURN_RIGHT, SHOOT, IDLE};
                Command(CommandType type, float x = 0, float y = 0);
                CommandType type;
                Vec2 pos;
        };
 
        Vehicle(GameObject& associated, std::string sprite, bool isPlayer, int frameCountW = 9, int frameCountH = 1);
        ~Vehicle();
        void Start() override;
        void Update(float dt) override;
        void Render() override;
        void Issue(Command task);
        void NotifyCollision(GameObject& other) override;
        void Damage(int damage);
        GameObject& GetObject() { return associated; }
 
        static Vehicle* player;
        void SetMaxSpeed(float v)      { maxSpeed = v; }
        void SetAcceleration(float v)  { acceleration = v; }
        void SetTurnSpeed(float v)     { turnSpeed = v; }
        float GetSpeed() const         { return currentSpeed; }
        float GetMaxSpeed() const      { return maxSpeed; }
        float GetAngle() const         { return angleDeg; }
        void SetAngle(float deg)       { angleDeg = deg; associated.angleDeg = deg; }
        bool IsPlayer() const          { return isPlayer; }
        static const std::vector<Vehicle*>& All() { return allVehicles; }
        int GetHp() const              { return hp; }
        void SetCarryingPackage(bool carrying) { carryingPackage = carrying; }
        bool IsCarryingPackage() const { return carryingPackage; }

        // Hitbox de colisão com o mapa, em px, do veículo visível dentro do
        // frame (que tem bastante área transparente). offset é o deslocamento
        // do centro do veículo em relação ao centro do frame, com o sprite
        // na orientação original (sem rotação). Sem chamar isto, a colisão
        // usa o frame inteiro (associated.box).
        void SetHitbox(float w, float h, float offsetX = 0.0f, float offsetY = 0.0f);
        // Hitbox atual no mundo (caixa alinhada aos eixos que envolve o
        // veículo rotacionado).
        Rect GetHitbox() const { return HitboxAt(associated.box, angleDeg); }
        Sound engineSound;
        Sound crashSound;
        Sound brakeSound;
 
    private:
        Rect HitboxAt(const Rect& box, float angle) const;

        // Colisão entre veículos: só jogador x NPC (NPCs se atravessam,
        // para não travarem uns nos outros nos cruzamentos). Retorna true se
        // a hitbox "next" bate em outro veículo — a não ser que os dois já
        // estejam sobrepostos e o movimento os afaste, para nunca ficarem
        // presos um no outro.
        bool HitsOtherVehicle(const Rect& next, const Rect& current) const;
        void OnVehicleCrash();

        // Todos os veículos vivos, para a colisão entre eles.
        static std::vector<Vehicle*> allVehicles;

        // Hitbox (ver SetHitbox)
        bool hasHitbox = false;
        float hitboxW = 0.0f;
        float hitboxH = 0.0f;
        float hitboxOffsetX = 0.0f;
        float hitboxOffsetY = 0.0f;

        // Sprite
        std::string spritePath;
        int spriteFrameCountW;
        int spriteFrameCountH;
 
        // Física do carro
        float currentSpeed;      // velocidade escalar atual (px/s)
        float maxSpeed;          // velocidade máxima para frente
        float maxReverseSpeed;   // velocidade máxima para ré
        float acceleration;      // taxa de aceleração (px/s²)
        float brakeForce;        // taxa de frenagem (px/s²)
        float friction;          // desaceleração natural (px/s²)
        float turnSpeed;         // graus por segundo de giro
        float angleDeg;          // ângulo atual do carro em graus
 
        std::queue<Command> taskQueue;
 
        // Comandos recebidos neste frame
        bool inputAccel;
        bool inputBrake;
        bool inputLeft;
        bool inputRight;
 
        int hp;
        bool isPlayer;
        bool carryingPackage;
        Timer deathTimer;
        Timer hitTimer;
};
 
#endif
