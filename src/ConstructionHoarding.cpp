#include "ConstructionHoarding.h"
#include "Camera.h"
#include "Game.h"
#include "TileMap.h"

namespace {
constexpr int kLotTile = 11;          // terreno vazio na camada de colisão
constexpr int kPieceW = 32;           // tamanho de uma peça na spritesheet
constexpr int kPieceH = 88;
constexpr int kPieceGround = 80;      // linha do chão dentro da peça
constexpr int kScale = 2;             // escala de desenho das peças
constexpr int kCell = kPieceW * kScale;  // passo da grade do tapume (px)
constexpr int kSignCells = 4;         // a placa ocupa 4 peças
constexpr int kSignSpacing = 24;      // no máximo uma placa a cada N peças
constexpr int kStraightPanel = 10;    // quadro do painel reto (só O + L)
constexpr int kScreenW = 1280;
constexpr int kScreenH = 720;
constexpr SDL_Color kGroundColor = {184, 110, 60, 255};  // laranja cor de terra
}  // namespace

ConstructionHoarding::ConstructionHoarding(GameObject& associated, TileMap* tileMap)
    : Component(associated) {
    SDL_Renderer* renderer = Game::GetInstance().GetRenderer();
    sheet.Open(renderer, "recursos/img/tapume/tapume_spritesheet.png");
    sheet.SetFrameCount(4, 4);
    sign.Open(renderer, "recursos/img/tapume/tapume_placa.png");
    Build(tileMap);
}

void ConstructionHoarding::Build(TileMap* tileMap) {
    if (!tileMap || tileMap->GetTileWidth() % kCell != 0) return;

    const int cellsPerTileX = tileMap->GetTileWidth() / kCell;
    const int cellsPerTileY = tileMap->GetTileHeight() / kCell;
    const int gridW = tileMap->GetWidth() * cellsPerTileX;
    const int gridH = tileMap->GetHeight() * cellsPerTileY;

    // Célula da grade dentro de um terreno vazio?
    auto inLot = [&](int fx, int fy) {
        if (fx < 0 || fy < 0 || fx >= gridW || fy >= gridH) return false;
        return tileMap->At(fx / cellsPerTileX, fy / cellsPerTileY, 1) == kLotTile;
    };

    // Tapume nas células do terreno que encostam (inclusive na diagonal)
    // em algo fora dele: forma o contorno fechado de cada terreno.
    std::vector<char> fence(static_cast<size_t>(gridW) * gridH, 0);
    auto hasFence = [&](int fx, int fy) {
        if (fx < 0 || fy < 0 || fx >= gridW || fy >= gridH) return false;
        return fence[static_cast<size_t>(fy) * gridW + fx] != 0;
    };
    for (int fy = 0; fy < gridH; ++fy) {
        for (int fx = 0; fx < gridW; ++fx) {
            if (!inLot(fx, fy)) continue;
            bool edge = false;
            for (int dy = -1; dy <= 1 && !edge; ++dy)
                for (int dx = -1; dx <= 1 && !edge; ++dx)
                    if (!inLot(fx + dx, fy + dy)) edge = true;
            if (edge) fence[static_cast<size_t>(fy) * gridW + fx] = 1;
        }
    }

    const float originX = static_cast<float>(tileMap->GetX());
    const float originY = static_cast<float>(tileMap->GetY());

    // Chão de terra: um retângulo por tile de terreno, recuado nos lados que
    // dão para fora do terreno para terminar na linha do tapume — no centro
    // dos postes nas laterais e na base do painel no lado de cima.
    const int tw = tileMap->GetTileWidth();
    const int th = tileMap->GetTileHeight();
    auto lotTile = [&](int tx, int ty) {
        return tx >= 0 && ty >= 0 && tx < tileMap->GetWidth() && ty < tileMap->GetHeight() &&
               tileMap->At(tx, ty, 1) == kLotTile;
    };
    for (int ty = 0; ty < tileMap->GetHeight(); ++ty) {
        for (int tx = 0; tx < tileMap->GetWidth(); ++tx) {
            if (!lotTile(tx, ty)) continue;
            const int left = lotTile(tx - 1, ty) ? 0 : kCell / 2;
            const int right = lotTile(tx + 1, ty) ? 0 : kCell / 2;
            const int top = lotTile(tx, ty - 1) ? 0 : kCell;
            ground.push_back({static_cast<int>(originX) + tx * tw + left,
                              static_cast<int>(originY) + ty * th + top,
                              tw - left - right, th - top});
        }
    }

    // Percorre linha a linha (de cima para baixo, para a peça de baixo ficar
    // na frente). Trechos de painéis retos longos ganham placas.
    for (int fy = 0; fy < gridH; ++fy) {
        const float y = originY + (fy + 1) * kCell - kPieceGround * kScale;

        int fx = 0;
        while (fx < gridW) {
            if (!hasFence(fx, fy)) { ++fx; continue; }

            auto frameAt = [&](int x) {
                const int n = hasFence(x, fy - 1), e = hasFence(x + 1, fy);
                const int s = hasFence(x, fy + 1), w = hasFence(x - 1, fy);
                return (s + 2 * w) * 4 + (n + 2 * e);
            };

            // Trecho de painéis retos começando aqui.
            int runEnd = fx;
            while (runEnd < gridW && hasFence(runEnd, fy) && frameAt(runEnd) == kStraightPanel) ++runEnd;
            const int runLen = runEnd - fx;

            if (runLen == 0) {
                pieces.push_back({originX + fx * kCell, y, frameAt(fx)});
                ++fx;
                continue;
            }

            // Placas centradas no trecho, espaçadas de kSignSpacing peças.
            const int signs = runLen >= kSignCells * 2 ? runLen / kSignSpacing + 1 : 0;
            std::vector<int> signStarts;
            for (int i = 0; i < signs; ++i) {
                const int center = fx + (runLen * (2 * i + 1)) / (2 * signs);
                signStarts.push_back(center - kSignCells / 2);
            }

            for (int x = fx; x < runEnd;) {
                bool placedSign = false;
                for (int start : signStarts) {
                    if (x == start) {
                        pieces.push_back({originX + x * kCell, y, -1});
                        x += kSignCells;
                        placedSign = true;
                        break;
                    }
                }
                if (!placedSign) {
                    pieces.push_back({originX + x * kCell, y, kStraightPanel});
                    ++x;
                }
            }
            fx = runEnd;
        }
    }
}

void ConstructionHoarding::Update(float dt) { (void)dt; }

void ConstructionHoarding::Render() {
    SDL_Renderer* renderer = Game::GetInstance().GetRenderer();
    const int pieceW = kPieceW * kScale;
    const int pieceH = kPieceH * kScale;
    const int signW = pieceW * kSignCells;

    // Chão de terra primeiro, para o tapume ficar por cima.
    SDL_SetRenderDrawColor(renderer, kGroundColor.r, kGroundColor.g, kGroundColor.b, kGroundColor.a);
    for (const SDL_Rect& r : ground) {
        const SDL_Rect dst = {r.x - static_cast<int>(Camera::pos.x),
                              r.y - static_cast<int>(Camera::pos.y), r.w, r.h};
        if (dst.x + dst.w < 0 || dst.x > kScreenW || dst.y + dst.h < 0 || dst.y > kScreenH) continue;
        SDL_RenderFillRect(renderer, &dst);
    }

    for (const Piece& p : pieces) {
        const int w = p.frame < 0 ? signW : pieceW;
        const float sx = p.x - Camera::pos.x;
        const float sy = p.y - Camera::pos.y;
        if (sx + w < 0 || sx > kScreenW || sy + pieceH < 0 || sy > kScreenH) continue;

        if (p.frame < 0) {
            sign.Render(renderer, static_cast<int>(p.x), static_cast<int>(p.y), signW, pieceH);
        } else {
            sheet.SetFrame(p.frame);
            sheet.Render(renderer, static_cast<int>(p.x), static_cast<int>(p.y), pieceW, pieceH);
        }
    }
}
