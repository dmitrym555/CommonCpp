//
// Handman text editor & file manager project
// Created by Dmitry Melnik in 2025-2026
//

#ifndef CLCTERM_H
#define CLCTERM_H

#include <cstdint>
#include <string>
#include <string_view>

// --- Существующие коды клавиш ---
#define KEY_DOWN        0x5B42          /* down-arrow key */
#define KEY_UP          0x5B41          /* up-arrow key */
#define KEY_LEFT        0x5B44          /* left-arrow key */
#define KEY_RIGHT       0x5B43          /* right-arrow key */
#define KEY_END         0x5B46          /* end key */
#define KEY_HOME        0x5B48          /* home key */
#define KEY_DELETE      0x5B337E        /* delete key */
#define KEY_BACKSPACE   0x7F            /* backspace key */
#define KEY_ENTER       0x0D            /* enter/send key */
#define KEY_TAB         0x09            /* tab key */
#define KEY_ESC         0x1B            /* single Escape key */

#define KEY_PGDOWN      0x5B367E
#define KEY_PGUP        0x5B357E

#define CTRL_DOWN       0x5B313B3542
#define CTRL_UP         0x5B313B3541

#define SHIFT_UP        0x5B313B3241
#define SHIFT_DOWN      0x5B313B3242
#define SHIFT_LEFT      0x5B313B3244
#define SHIFT_RIGHT     0x5B313B3243

#define SHIFT_HOME      0x5B313B3248
#define SHIFT_END       0x5B313B3246

#define CTRL_PGUP       0x5B353B357E
#define CTRL_PGDOWN     0x5B363B357E

#define CTRL_HOME       0x5B313B3548
#define CTRL_END        0x5B313B3546

#define KEY_F0          0x4F4F
#define KEY_F(n)        (KEY_F0+(n))

// Функциональные клавиши F1-F10
#define KEY_F1          0x4F50          /* \eOP */
#define KEY_F1_ALT      0x5B31317E      /* \e[11~ */
#define KEY_F2          0x4F51          /* \eOQ */
#define KEY_F2_ALT      0x5B31327E      /* \e[12~ */
#define KEY_F3          0x4F52          /* \eOR */
#define KEY_F3_ALT      0x5B31337E      /* \e[13~ */
#define KEY_F4          0x4F53          /* \eOS */
#define KEY_F4_ALT      0x5B31347E      /* \e[14~ */
#define KEY_F5          0x5B31357E      /* \e[15~ */
#define KEY_F6          0x5B31377E      /* \e[17~ */
#define KEY_F7          0x5B31387E      /* \e[18~ */
#define KEY_F8          0x5B31397E      /* \e[19~ */
#define KEY_F9          0x5B32307E      /* \e[20~ */
#define KEY_F10         0x5B32317E      /* \e[21~ */

#define SHIFT_F7        0x5B31383B327E

#define CTRL_INS        0x5B323B357E
#define SHIFT_INS       0x6D5F7265734C6566

#define CTRL_C          3
#define CTRL_V          22
#define CTRL_X          24
#define CTRL_Z          26
#define CTRL_R          25

#define CTRL_BACKSLASH  0x1C            /* Ctrl+\ (Directory hotlist) */

#define KEY_RETURN      0x0D            /* carriage return (\r) */
#define CTRL_S          19              /* Ctrl+S (Quick search in panel) */

#define KEY_F7          0x5B31387E
#define SHIFT_F7        0x5B31383B327E
#define CTRL_F7         0x5B31383B357E      /* Ctrl+F7 (Find in files) */

constexpr uint64_t KEY_SHIFT_TAB = 0x5B5A; // ESC [ Z
constexpr uint64_t CTRL_O = 0x0F; // 15

constexpr uint64_t ALT_ENTER            = 0x010D;                // Alt+Enter (имя файла)
constexpr uint64_t ALT_SHIFT_ENTER      = 0x5B31333B3475ULL;     // Alt+Shift+Enter (полный путь файла)
constexpr uint64_t ALT_SHIFT_ENTER_ALT  = 0x5B32373B343B3133ULL; // Alt+Shift+Enter (modifyOtherKeys)
constexpr uint64_t SHIFT_ENTER          = 0x5B31333B3275ULL;     // Shift+Enter (путь панели со слэшем, CSI u)
constexpr uint64_t SHIFT_ENTER_ALT      = 0x5B32373B323B3133ULL; // Shift+Enter (modifyOtherKeys)

constexpr uint64_t CTRL_A = 0x01; // Ctrl+A (работает в любой раскладке)

#define SHIFT_F5        0x5B31353B327E  /* \e[15;2~ */
#define SHIFT_F6        0x5B31373B327E  /* \e[17;2~ */

#define KEY_INS         0x5B327E        /* \e[2~ (Insert) */
#define SHIFT_PGUP      0x5B353B327E    /* \e[5;2~ (Shift+PgUp) */
#define SHIFT_PGDOWN    0x5B363B327E    /* \e[6;2~ (Shift+PgDown) */


#define KEY_RESIZE      0x5B524553      /* Window resize event (SIGWINCH) */

// Для Alt+символ: CLCGetKey добавляет ведущий байт 0x01 (например, Alt+'i' -> 0x0169)
#define ALT_KEY(c)      (0x0100ULL | static_cast<uint64_t>(static_cast<uint8_t>(c)))

// --- Цвета и размеры ---
enum class CLCColor : uint8_t {
    Black = 0,
    Red = 1,
    Green = 2,
    Yellow = 3,
    Blue = 4,
    Magenta = 5,
    Cyan = 6,
    White = 7,
    Default = 9,

    BrightBlack = 60,
    BrightRed = 61,
    BrightGreen = 62,
    BrightYellow = 63,
    BrightBlue = 64,
    BrightMagenta = 65,
    BrightCyan = 66,
    BrightWhite = 67
};

struct CLCSize {
    int cols = 80;
    int rows = 24;
};

enum class CLCCursorType { hidden = 0, visible = 1 };

// --- Управление терминалом и рендеринг ---
int CLCInit();
void CLCRestore();
void CLCsuspend();
void CLCresume();

CLCSize CLCgetSize();

void CLCmove(int col, int row);
void CLCsetColor(CLCColor fg, CLCColor bg, bool bold = false);
void CLCresetColor();

void CLCsetColor256(uint8_t fg, uint8_t bg, bool bold = false);

void CLCprint(int col, int row, const char* str);
void CLCprint(int col, int row, const std::string& str);
void CLCprint(int col, int row, std::string_view str);
void CLCprint(const std::string& str, int pos, int len );

void CLCclear();
void CLCreserve();
void CLCrefresh();

void CLCCursorShow(CLCCursorType type = CLCCursorType::visible);

// --- Ввод ---
std::string CLCkeyname(int chr);
int CLCGetKey(char* outbuf);

#endif // CLCTERM_H












