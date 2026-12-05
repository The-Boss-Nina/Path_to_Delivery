#pragma once

#include "Component.h"
#include "Vec2.h"

class TileMap;
class Vehicle;

// "Motorista" dos veículos NPC: anda pelas ruas do mapa (camada 0 do
// TileMap), sempre na faixa da direita, escolhendo um caminho aleatório em
// cada cruzamento. Comanda o Vehicle do mesmo GameObject do jeito que o
// DeliveryPlayer faz com o teclado.
class NpcDriver : public Component {
public:
    // A velocidade máxima do NPC é esta fração da velocidade máxima do jogador.
    static constexpr float kPlayerSpeedFraction = 0.2f;

    // (targetTileX, targetTileY) é o primeiro tile de rua para onde o NPC
    // vai, seguindo na direção (dirX, dirY).
    NpcDriver(GameObject& associated, TileMap* tileMap,
              int targetTileX, int targetTileY, int dirX, int dirY);

    void Update(float dt) override;
    void Render() override;

    // Funções auxiliares usadas também para posicionar os NPCs no mapa.
    static bool IsStreet(TileMap* tileMap, int x, int y);
    // Ponto no meio da faixa da direita do tile, para quem anda em (dirX, dirY).
    static Vec2 LanePoint(TileMap* tileMap, int tileX, int tileY, int dirX, int dirY);
    // Ângulo do Vehicle (graus, 0 = para cima, sentido horário) para (dirX, dirY).
    static float AngleFor(float dirX, float dirY);

private:
    void ChooseNextTile();
    // true se há outro veículo logo à frente, na mesma faixa.
    bool VehicleAhead(const Vehicle& self) const;

    TileMap* tileMap;
    int targetTileX;
    int targetTileY;
    int dirX;
    int dirY;
    float waitTime;    // há quanto tempo está parado esperando o da frente
    float ignoreTime;  // tempo restante ignorando o da frente (destravar)
};
