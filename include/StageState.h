#pragma once

#include "DeliveryPlayer.h"
#include "Music.h"
#include "State.h"
#include "TileMap.h"
#include "Rect.h"
#include <vector>

class TileSet;
class Delivery;
class Text;

class StageState : public State {
public:
    StageState(VehicleType selectedVehicle = VehicleType::HARLEY);
    ~StageState();

    void LoadAssets() override;
    void Update(float dt) override;
    void Render() override;
    void Start() override;
    void Pause() override;
    void Resume() override;
    bool IsCollidingWithTileMap(const Rect& rect) override;

private:
    VehicleType selectedVehicle;
    TileSet* tileSet;
    Music backgroundMusic;
    TileMap* tileMap;

    Delivery* delivery;
    Text* timeText;
    Text* goalText;
    Text* deliveryCountText;
    Text* endBannerText;
    GameObject* endBannerObj;

    float timeRemaining;
    bool gameEnded;
    int lastDisplayedSeconds;
    int lastDisplayedCount;
    int deliveryGoal;

    // Barreiras de trânsito nas pontas das ruas sem continuidade, e a área
    // atrás delas que os veículos não podem atravessar.
    void PlaceStreetEndBarriers();
    std::vector<Rect> barrierBlockers;
};
