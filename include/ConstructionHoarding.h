#pragma once

#include "Component.h"
#include "Sprite.h"
#include <vector>

class TileMap;

// Tapume de construção em volta dos terrenos vazios (tile 11 da camada de
// colisão do mapa, nas extremidades da cidade).
//
// recursos/img/tapume/tapume_spritesheet.png é um autotile 4x4 de peças
// 32x88: a peça de cada célula depende de quais vizinhas também têm tapume
// (coluna = N + 2*L, linha = S + 2*O). tapume_placa.png ("EM CONSTRUÇÃO")
// substitui 4 painéis retos seguidos em trechos horizontais longos.
//
// São milhares de peças, então tudo fica num único componente que desenha
// só o que está na tela, em vez de um GameObject por peça.
class ConstructionHoarding : public Component {
public:
    ConstructionHoarding(GameObject& associated, TileMap* tileMap);

    void Update(float dt) override;
    void Render() override;

private:
    struct Piece {
        float x, y;  // canto superior esquerdo no mundo (px)
        int frame;   // quadro do autotile, ou -1 para a placa
    };

    void Build(TileMap* tileMap);

    Sprite sheet;
    Sprite sign;
    std::vector<Piece> pieces;     // ordenadas de cima para baixo
    std::vector<SDL_Rect> ground;  // chão de terra dentro dos tapumes (mundo)
};
