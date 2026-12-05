#include "DeliveryPlayer.h"
#include "GameObject.h"
#include "InputManager.h"
#include "Vehicle.h"
#include <SDL.h>

DeliveryPlayer::DeliveryPlayer(GameObject& associated, VehicleType type)
    : Component(associated), type(type) {}

void DeliveryPlayer::Start() {
    Vehicle* v = associated.GetComponent<Vehicle>();
    if (!v) return;

    // Cada veículo tem características próprias de física.
    // SetHitbox(largura, altura, offsetX, offsetY): tamanho do veículo visível
    // dentro do frame da spritesheet, medido nas imagens (o frame tem muita
    // área transparente). offset = centro do veículo - centro do frame.
    switch (type) {
        case VehicleType::HARLEY:
            // harley_luz.png: frame 128x192, moto ~18x56 na parte de baixo
            v->SetHitbox(20.0f, 56.0f, 0.0f, 31.0f);
            v->SetMaxSpeed(720.0f);
            v->SetAcceleration(220.0f);
            v->SetTurnSpeed(130.0f);
            v->engineSound.Open("recursos/sound/MOTO1.wav");
            v->brakeSound.Open("recursos/sound/FREIO.wav");
            break;
        case VehicleType::VESPA:
            // V3vezpa.png: frame 128x128, scooter ~32x52 centralizada
            v->SetHitbox(32.0f, 52.0f);
            v->SetMaxSpeed(640.0f);
            v->SetAcceleration(180.0f);
            v->SetTurnSpeed(150.0f);
            v->engineSound.Open("recursos/sound/MOTO2.wav");
            v->brakeSound.Open("recursos/sound/FREIO.wav");
            break;
        case VehicleType::BUGGY:
            v->SetMaxSpeed(520.0f);
            v->SetAcceleration(280.0f);
            v->SetTurnSpeed(100.0f);
            v->engineSound.Open("recursos/sound/CARRO1.wav");
            v->brakeSound.Open("recursos/sound/FREIO.wav");
            break;
        case VehicleType::UNO:
            // uno_luz.png: frame 128x256, carro ~50x82 na parte de baixo
            v->SetHitbox(50.0f, 82.0f, 0.0f, 62.0f);
            v->SetMaxSpeed(660.0f);
            v->SetAcceleration(200.0f);
            v->SetTurnSpeed(140.0f);
            v->engineSound.Open("recursos/sound/CARRO1.wav");
            v->brakeSound.Open("recursos/sound/FREIO.wav");
            break;
        case VehicleType::MUSTANG:
            // V3_mustang0008-sheet.png: frame 128x128, carro ~70x122 centralizado
            v->SetHitbox(70.0f, 122.0f);
            v->SetMaxSpeed(760.0f);
            v->SetAcceleration(240.0f);
            v->SetTurnSpeed(110.0f);
            v->engineSound.Open("recursos/sound/CARRO3.wav");
            v->brakeSound.Open("recursos/sound/FREIO.wav");
            break;
    }
}

void DeliveryPlayer::Update(float dt) {
    (void)dt;

    Vehicle* v = associated.GetComponent<Vehicle>();
    if (!v) return;

    InputManager& input = InputManager::GetInstance();

    if (input.IsKeyDown(SDLK_w) || input.IsKeyDown(UP_ARROW_KEY))
        v->Issue(Vehicle::Command(Vehicle::Command::ACCELERATE));

    if (input.IsKeyDown(SDLK_s) || input.IsKeyDown(DOWN_ARROW_KEY))
        v->Issue(Vehicle::Command(Vehicle::Command::BRAKE));

    if (input.IsKeyDown(SDLK_a) || input.IsKeyDown(LEFT_ARROW_KEY))
        v->Issue(Vehicle::Command(Vehicle::Command::TURN_LEFT));

    if (input.IsKeyDown(SDLK_d) || input.IsKeyDown(RIGHT_ARROW_KEY))
        v->Issue(Vehicle::Command(Vehicle::Command::TURN_RIGHT));
}

void DeliveryPlayer::Render() {}