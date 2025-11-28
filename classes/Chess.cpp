#include "Chess.h"
#include "ChessSquare.h"
#include "Bit.h"
#include "BitHolder.h"
#include <sstream>
#include <cctype>
#include <cmath>
#include <vector>
#include <algorithm>

namespace ClassGame {

// =============================================================
// Bitboard Helper Types and Functions
// =============================================================
using U64 = uint64_t;

static inline int toIndex(int x, int y) {
    return y * 8 + x;
}

static U64 getOccupancyBitboard(Grid* grid) {
    U64 occ = 0;
    grid->forEachSquare([&](ChessSquare* sq, int x, int y) {
        if (sq && sq->bit()) {
            occ |= (1ULL << toIndex(x, y));
        }
    });
    return occ;
}

static U64 getPlayerOccupancyBitboard(Grid* grid, int playerNumber) {
    U64 occ = 0;
    grid->forEachSquare([&](ChessSquare* sq, int x, int y) {
        Bit* b = sq->bit();
        if (b && b->getOwner()->playerNumber() == playerNumber) {
            occ |= (1ULL << toIndex(x, y));
        }
    });
    return occ;
}

// Bitboard attacks (Basic lookups)
static U64 getRookAttacks(int square, U64 occupancy) {
    U64 attacks = 0;
    int r = square / 8;
    int f = square % 8;
    for (int y = r + 1; y < 8; y++) { U64 bit = (1ULL << (y * 8 + f)); attacks |= bit; if (occupancy & bit) break; }
    for (int y = r - 1; y >= 0; y--) { U64 bit = (1ULL << (y * 8 + f)); attacks |= bit; if (occupancy & bit) break; }
    for (int x = f + 1; x < 8; x++) { U64 bit = (1ULL << (r * 8 + x)); attacks |= bit; if (occupancy & bit) break; }
    for (int x = f - 1; x >= 0; x--) { U64 bit = (1ULL << (r * 8 + x)); attacks |= bit; if (occupancy & bit) break; }
    return attacks;
}

static U64 getBishopAttacks(int square, U64 occupancy) {
    U64 attacks = 0;
    int r = square / 8;
    int f = square % 8;
    for (int i = 1; r + i < 8 && f + i < 8; i++) { U64 bit = (1ULL << ((r + i) * 8 + (f + i))); attacks |= bit; if (occupancy & bit) break; }
    for (int i = 1; r + i < 8 && f - i >= 0; i++) { U64 bit = (1ULL << ((r + i) * 8 + (f - i))); attacks |= bit; if (occupancy & bit) break; }
    for (int i = 1; r - i >= 0 && f + i < 8; i++) { U64 bit = (1ULL << ((r - i) * 8 + (f + i))); attacks |= bit; if (occupancy & bit) break; }
    for (int i = 1; r - i >= 0 && f - i >= 0; i++) { U64 bit = (1ULL << ((r - i) * 8 + (f - i))); attacks |= bit; if (occupancy & bit) break; }
    return attacks;
}

static U64 getQueenAttacks(int square, U64 occupancy) {
    return getRookAttacks(square, occupancy) | getBishopAttacks(square, occupancy);
}


// =============================================================
// Constructor / Destructor
// =============================================================
Chess::Chess()
{
    _grid = new Grid(8, 8);
}

Chess::~Chess()
{
    delete _grid;
}

// =============================================================
// Helpers
// =============================================================
ChessPiece Chess::tagToPiece(int tag) const
{
    int v = tag;
    if (v >= 128) v -= 128;
    switch (v) {
        case 1: return Pawn;
        case 2: return Knight;
        case 3: return Bishop;
        case 4: return Rook;
        case 5: return Queen;
        case 6: return King;
        default: return NoPiece;
    }
}

void Chess::setUpBoard()
{
    setNumberOfPlayers(2);
    _grid->initializeChessSquares(pieceSize, "boardsquare.png");
    FENtoBoard("RNBQKBNR/PPPPPPPP/8/8/8/8/pppppppp/rnbqkbnr");
    startGame();
}

void Chess::stopGame()
{
    _grid->forEachSquare([](ChessSquare* sq, int, int) {
        sq->destroyBit();
    });
}

// =============================================================
// FEN Loader
// =============================================================
static inline bool isPieceChar(char c) {
    return std::string("pnbrqkPNBRQK").find(c) != std::string::npos;
}

void Chess::FENtoBoard(const std::string &fen)
{
    stopGame();
    int x = 0, y = 0;
    for (char c : fen) {
        if (c == '/') { y++; x = 0; continue; }
        if (c >= '1' && c <= '8') { x += (c - '0'); continue; }
        if (!isPieceChar(c)) continue;
        bool white = std::isupper((unsigned char)c);
        ChessPiece p = NoPiece;
        switch (std::tolower((unsigned char)c)) {
            case 'p': p = Pawn; break; case 'n': p = Knight; break;
            case 'b': p = Bishop; break; case 'r': p = Rook; break;
            case 'q': p = Queen; break; case 'k': p = King; break;
        }
        Bit* bit = PieceForPlayer(white ? 0 : 1, p);
        ChessSquare* sq = _grid->getSquare(x, y);
        if (sq && bit) {
            ImVec2 pos = sq->getPosition();
            pos.x += pieceSize / 2; pos.y += pieceSize / 2;
            bit->setCenterPosition(pos);
            sq->setBit(bit);
        }
        x++;
    }
}

Bit* Chess::PieceForPlayer(const int playerNum, ChessPiece piece)
{
    const char* file = nullptr;
    if (playerNum == 0) { // White
        if (piece == Pawn) file="w_pawn.png"; else if (piece == Knight) file="w_knight.png";
        else if (piece == Bishop) file="w_bishop.png"; else if (piece == Rook) file="w_rook.png";
        else if (piece == Queen) file="w_queen.png"; else if (piece == King) file="w_king.png";
    } else { // Black
        if (piece == Pawn) file="b_pawn.png"; else if (piece == Knight) file="b_knight.png";
        else if (piece == Bishop) file="b_bishop.png"; else if (piece == Rook) file="b_rook.png";
        else if (piece == Queen) file="b_queen.png"; else if (piece == King) file="b_king.png";
    }
    Bit* bit = new Bit();
    bit->setOwner(getPlayerAt(playerNum));
    bit->setGameTag((playerNum == 0 ? 0 : 128) + (int)piece);
    bit->LoadTextureFromFile(file);
    bit->setSize(pieceSize, pieceSize);
    return bit;
}

// =============================================================
// State Save / Load
// =============================================================
std::string Chess::initialStateString() { return std::string(64, '0'); }

char Chess::pieceNotation(int x, int y) const
{
    ChessSquare* sq = _grid->getSquare(x, y);
    if (!sq || !sq->bit()) return '0';
    int tag = sq->bit()->gameTag();
    static const char* w="0PNBRQK";
    static const char* b="0pnbrqk";
    if (tag >= 128) return b[tag-128];
    return w[tag];
}

std::string Chess::stateString()
{
    std::string s;
    s.reserve(64);
    for (int y=0; y<8; y++) for (int x=0; x<8; x++) s.push_back(pieceNotation(x, y));
    return s;
}

void Chess::setStateString(const std::string &s)
{
    stopGame();
    int idx=0;
    for (int y=0; y<8; y++) for (int x=0; x<8; x++) {
        char c = s[idx++];
        if (c=='0') continue;
        bool white = std::isupper((unsigned char)c);
        ChessPiece p = NoPiece;
        switch (std::tolower((unsigned char)c)) {
            case 'p': p=Pawn; break; case 'n': p=Knight; break;
            case 'b': p=Bishop; break; case 'r': p=Rook; break;
            case 'q': p=Queen; break; case 'k': p=King; break;
        }
        ChessSquare* sq = _grid->getSquare(x, y);
        Bit* bit = PieceForPlayer(white?0:1, p);
        ImVec2 pos = sq->getPosition();
        pos.x += pieceSize/2; pos.y += pieceSize/2;
        bit->setCenterPosition(pos);
        sq->setBit(bit);
    }
}

// =============================================================
// Core Game Logic & Move Validation
// =============================================================
bool Chess::actionForEmptyHolder(BitHolder &) { return false; }

void Chess::holderToXY(BitHolder &h, int &x, int &y) const
{
    x=-1; y=-1;
    _grid->forEachSquare([&](ChessSquare* sq,int sx,int sy){
        if(&h == sq){ x=sx; y=sy; }
    });
}

bool Chess::canBitMoveFrom(Bit &bit, BitHolder &src)
{
    if (!src.bit()) return false;
    int pieceColor = (bit.gameTag() >= 128 ? 1 : 0);
    return pieceColor == getCurrentPlayer()->playerNumber();
}

bool Chess::canBitMoveFromTo(Bit &bit, BitHolder &src, BitHolder &dst)
{
    int sx,sy,dx,dy;
    holderToXY(src,sx,sy);
    holderToXY(dst,dx,dy);

    ChessPiece p = tagToPiece(bit.gameTag());
    int playerNum = getCurrentPlayer()->playerNumber();

    // 1. Pseudo-Legal Checks (Geometry & Obstacles)
    bool pseudoLegal = false;

    // Sliding Pieces
    if (p == Rook || p == Bishop || p == Queen) {
        U64 occ = getOccupancyBitboard(_grid);
        U64 attacks = 0;
        int srcIdx = toIndex(sx, sy);
        if (p == Rook)   attacks = getRookAttacks(srcIdx, occ);
        if (p == Bishop) attacks = getBishopAttacks(srcIdx, occ);
        if (p == Queen)  attacks = getQueenAttacks(srcIdx, occ);
        
        // Cannot capture own pieces
        U64 friendly = getPlayerOccupancyBitboard(_grid, playerNum);
        attacks &= ~friendly;

        int dstIdx = toIndex(dx, dy);
        if ((attacks & (1ULL << dstIdx)) != 0) pseudoLegal = true;
    }
    else if (p == Pawn)   pseudoLegal = legalPawnMove(bit,sx,sy,dx,dy);
    else if (p == Knight) pseudoLegal = legalKnightMove(bit,sx,sy,dx,dy);
    else if (p == King)   pseudoLegal = legalKingMove(bit,sx,sy,dx,dy);

    if (!pseudoLegal) return false;

    // 2. Safety Check: Does this move leave my King in check?
    // This is required for a move to be fully legal.
    return isMoveSafe(sx, sy, dx, dy, p, playerNum);
}

// =============================================================
// Helper: Check Safety (Lookahead)
// =============================================================
bool Chess::isMoveSafe(int sx, int sy, int dx, int dy, ChessPiece movingPiece, int playerNum)
{
    // Find where my king is right now
    int kx, ky;
    findKing(playerNum, kx, ky);

    // If the moving piece IS the king, the king's new pos is (dx, dy)
    if (movingPiece == King) {
        kx = dx; 
        ky = dy;
    }

    // Check if the king's position would be under attack after the move
    // We pass the "Hypothetical Move" parameters:
    // ignoreX/Y = sx,sy (source is empty)
    // tempX/Y   = dx,dy (dest is occupied by movingPiece)
    int enemy = (playerNum == 0) ? 1 : 0;
    
    if (isSquareAttacked(kx, ky, enemy, sx, sy, dx, dy, movingPiece)) {
        return false; // Move is illegal because King is in check
    }

    return true;
}

// =============================================================
// Attack Detection Logic
// =============================================================
void Chess::findKing(int playerNum, int &kx, int &ky)
{
    kx = -1; ky = -1;
    _grid->forEachSquare([&](ChessSquare* sq, int x, int y) {
        if (sq && sq->bit()) {
            int tag = sq->bit()->gameTag();
            int owner = (tag >= 128) ? 1 : 0;
            ChessPiece p = tagToPiece(tag);
            if (p == King && owner == playerNum) {
                kx = x; ky = y;
            }
        }
    });
}

// Complex function to determine if (x,y) is attacked by enemy
// considering a hypothetical move (ignoreX,Y is empty, tempX,Y has tempPiece)
bool Chess::isSquareAttacked(int x, int y, int enemyPlayer, int ignoreX, int ignoreY, int tempX, int tempY, ChessPiece tempPiece)
{
    // Directions for Sliding Pieces
    int rookDirs[4][2] = {{0,1}, {0,-1}, {1,0}, {-1,0}};
    int bishopDirs[4][2] = {{1,1}, {1,-1}, {-1,1}, {-1,-1}};
    
    // 1. Check Pawn Attacks
    // Enemy pawns attack from "their forward" diagonals.
    // If enemy is White (0), they are at top moving down? No, White is bottom (y=0).
    // Enemy White pawns attack (x,y) from (x±1, y-1).
    // Enemy Black pawns attack (x,y) from (x±1, y+1).
    int pawnDir = (enemyPlayer == 0) ? -1 : 1; // Direction FROM the pawn TO the square
    // Actually, simple logic: look at (x±1, y - forwardDir of enemy)
    // White pawns move +1 Y. They attack from (x±1, y-1).
    // Black pawns move -1 Y (Wait, board setup: White y=0, Black y=7).
    // So White moves +y, Black moves -y.
    // If checking if Black King is attacked by White Pawn: Look at (x±1, y-1).
    
    int attackFromY = y - ((enemyPlayer == 0) ? 1 : -1); 
    if (isInside(x - 1, attackFromY)) {
        // Check content
        if (x-1 == tempX && attackFromY == tempY) { if (tempPiece == Pawn && (tempPiece != NoPiece /*check owner implicit by caller? No, tempPiece is Mine*/)) {} /* Wait, tempPiece is MY piece, cannot be enemy pawn */ }
        else if (x-1 == ignoreX && attackFromY == ignoreY) {} // Empty
        else {
            Bit* b = _grid->getSquare(x - 1, attackFromY)->bit();
            if (b && (b->gameTag() >= 128 ? 1 : 0) == enemyPlayer && tagToPiece(b->gameTag()) == Pawn) return true;
        }
    }
    if (isInside(x + 1, attackFromY)) {
         if (x+1 == tempX && attackFromY == tempY) { /* My piece */ }
         else if (x+1 == ignoreX && attackFromY == ignoreY) {} 
         else {
            Bit* b = _grid->getSquare(x + 1, attackFromY)->bit();
            if (b && (b->gameTag() >= 128 ? 1 : 0) == enemyPlayer && tagToPiece(b->gameTag()) == Pawn) return true;
         }
    }

    // 2. Check Knight Attacks
    int knightMoves[8][2] = {{1,2},{1,-2},{-1,2},{-1,-2},{2,1},{2,-1},{-2,1},{-2,-1}};
    for (auto& m : knightMoves) {
        int tx = x + m[0]; int ty = y + m[1];
        if (!isInside(tx, ty)) continue;
        if (tx == ignoreX && ty == ignoreY) continue;
        
        bool isEnemy = false;
        ChessPiece p = NoPiece;
        
        if (tx == tempX && ty == tempY) {
            // This contains MY piece (from the move). It blocks. Cannot be enemy.
            continue; 
        } else {
            Bit* b = _grid->getSquare(tx, ty)->bit();
            if (b) {
                p = tagToPiece(b->gameTag());
                if ((b->gameTag() >= 128 ? 1 : 0) == enemyPlayer) isEnemy = true;
            }
        }
        
        if (isEnemy && p == Knight) return true;
    }

    // 3. Check Sliding Attacks (Rook/Queen)
    for (auto& d : rookDirs) {
        for (int i = 1; i < 8; i++) {
            int tx = x + d[0] * i;
            int ty = y + d[1] * i;
            if (!isInside(tx, ty)) break;

            ChessPiece p = NoPiece;
            bool isEnemy = false;

            if (tx == tempX && ty == tempY) {
                // My piece moved here. It blocks.
                break; 
            } else if (tx == ignoreX && ty == ignoreY) {
                // Empty. Continue ray.
                continue;
            } else {
                Bit* b = _grid->getSquare(tx, ty)->bit();
                if (b) {
                    p = tagToPiece(b->gameTag());
                    if ((b->gameTag() >= 128 ? 1 : 0) == enemyPlayer) isEnemy = true;
                    
                    if (isEnemy && (p == Rook || p == Queen)) return true;
                    // Any piece blocks
                    break; 
                }
            }
        }
    }

    // 4. Check Diagonal Attacks (Bishop/Queen)
    for (auto& d : bishopDirs) {
        for (int i = 1; i < 8; i++) {
            int tx = x + d[0] * i;
            int ty = y + d[1] * i;
            if (!isInside(tx, ty)) break;

            ChessPiece p = NoPiece;
            bool isEnemy = false;

            if (tx == tempX && ty == tempY) {
                break; // Blocked by my moved piece
            } else if (tx == ignoreX && ty == ignoreY) {
                continue; // Empty
            } else {
                Bit* b = _grid->getSquare(tx, ty)->bit();
                if (b) {
                    p = tagToPiece(b->gameTag());
                    if ((b->gameTag() >= 128 ? 1 : 0) == enemyPlayer) isEnemy = true;
                    
                    if (isEnemy && (p == Bishop || p == Queen)) return true;
                    break;
                }
            }
        }
    }

    // 5. Check King Attacks (Adjacent)
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            if (dx == 0 && dy == 0) continue;
            int tx = x + dx; int ty = y + dy;
            if (!isInside(tx, ty)) continue;
            
            if (tx == ignoreX && ty == ignoreY) continue;
            if (tx == tempX && ty == tempY) continue; // My piece
            
            Bit* b = _grid->getSquare(tx, ty)->bit();
            if (b) {
                if ((b->gameTag() >= 128 ? 1 : 0) == enemyPlayer && tagToPiece(b->gameTag()) == King) return true;
            }
        }
    }

    return false;
}

bool Chess::isInCheck(int playerNum)
{
    int kx, ky;
    findKing(playerNum, kx, ky);
    if (kx == -1) return false; // Should not happen unless king captured (bug)
    
    int enemy = (playerNum == 0) ? 1 : 0;
    return isSquareAttacked(kx, ky, enemy);
}

// =============================================================
// Win/Draw Condition
// =============================================================
// This checks if the *current* player (who just started their turn) has lost
Player* Chess::checkForWinner()
{
    int currentP = getCurrentPlayer()->playerNumber();
    
    // 1. Does current player have ANY legal move?
    if (playerHasLegalMove(currentP)) {
        return nullptr; // Game continues
    }

    // 2. No legal moves. Checkmate or Stalemate?
    if (isInCheck(currentP)) {
        // Current player is in check and has no moves -> Checkmate!
        // The Winner is the opponent.
        int winner = (currentP == 0) ? 1 : 0;
        return getPlayerAt(winner);
    }
    
    // Stalemate (No moves, not in check). 
    // Return nullptr for now as per function signature (logic usually handled in checkForDraw)
    return nullptr; 
}

bool Chess::playerHasLegalMove(int playerNum)
{
    // Brute force: Try every piece, every move.
    bool found = false;
    _grid->forEachSquare([&](ChessSquare* sq, int sx, int sy) {
        if (found) return; // Optimization: Stop if one found
        if (!sq || !sq->bit()) return;
        
        // Is it my piece?
        int owner = (sq->bit()->gameTag() >= 128) ? 1 : 0;
        if (owner != playerNum) return;

        // Try generating moves for this piece and see if any are legal
        // We can reuse 'canBitMoveFromTo' logic by iterating target squares
        for (int dy=0; dy<8; dy++) {
            for (int dx=0; dx<8; dx++) {
                if (dx==sx && dy==sy) continue;
                ChessSquare* dst = _grid->getSquare(dx, dy);
                if (canBitMoveFromTo(*(sq->bit()), *sq, *dst)) {
                    found = true;
                    return;
                }
            }
        }
    });
    return found;
}

// =============================================================
// Movement Logic (Step-based)
// =============================================================
bool Chess::legalPawnMove(Bit &bit,int sx,int sy,int dx,int dy)
{
    int color = (bit.gameTag()>=128?1:0); 
    int dir   = (color==0 ? 1 : -1); 
    int start = (color==0 ? 1 : 6); 
    ChessSquare* dst = _grid->getSquare(dx, dy);

    // forward
    if (dx==sx && dy==sy+dir)
        return !dst->bit();
    // double
    if (sx==dx && sy==start && dy==sy+2*dir) {
        ChessSquare* mid = _grid->getSquare(sx, sy+dir);
        return (!mid->bit() && !dst->bit());
    }
    // capture
    if (dy==sy+dir && std::abs(dx-sx)==1)
        return (dst->bit() && dst->bit()->getOwner()!=bit.getOwner());

    return false;
}

bool Chess::legalKnightMove(Bit &bit,int sx,int sy,int dx,int dy)
{
    int dxAbs = std::abs(dx-sx);
    int dyAbs = std::abs(dy-sy);
    if (!((dxAbs==1 && dyAbs==2) || (dxAbs==2 && dyAbs==1))) return false;
    ChessSquare* dst = _grid->getSquare(dx,dy);
    return (!dst->bit() || dst->bit()->getOwner()!=bit.getOwner());
}

bool Chess::legalKingMove(Bit &bit, int sx, int sy, int dx, int dy)
{
    int dxAbs = std::abs(dx - sx);
    int dyAbs = std::abs(dy - sy);
    if (dxAbs <= 1 && dyAbs <= 1 && (dxAbs + dyAbs > 0)) {
        ChessSquare* dst = _grid->getSquare(dx, dy);
        return (!dst->bit() || dst->bit()->getOwner() != bit.getOwner());
    }
    return false;
}

// =============================================================
// MOVE GENERATOR (Updated to respect Check)
// =============================================================
void Chess::runMoveGenerator()
{
    _generatedMovesText.clear();
    std::vector<std::string> moves;
    moves.reserve(40);

    // Iterate over all squares to find current player's pieces
    int playerColor = getCurrentPlayer()->playerNumber();
    
    _grid->forEachSquare([&](ChessSquare* sq, int x, int y) {
        if (!sq || !sq->bit()) return;
        int color = (sq->bit()->gameTag() >= 128 ? 1 : 0);
        if (color != playerColor) return;
        
        generateMovesForPiece(x, y, sq->bit(), moves);
    });

    std::stringstream ss;
    ss << "Generated " << moves.size() << " LEGAL moves:\n\n";
    for (auto &m : moves) ss << m << "\n";
    _generatedMovesText = ss.str();
}

void Chess::generateMovesForPiece(int x,int y, Bit* bit, std::vector<std::string>& moves)
{
    for(int dy=0; dy<8; dy++) {
        for(int dx=0; dx<8; dx++) {
            if (dx==x && dy==y) continue;
            ChessSquare* src = _grid->getSquare(x,y);
            ChessSquare* dst = _grid->getSquare(dx,dy);
            if (!src || !dst) continue;

            // This now calls the updated canBitMoveFromTo which checks for King Safety!
            if (canBitMoveFromTo(*bit,*src,*dst)) {
                std::string m="";
                m += (char)('a'+x); m += (char)('1'+y); 
                m += " -> ";
                m += (char)('a'+dx); m += (char)('1'+dy);
                moves.push_back(m);
            }
        }
    }
}

}