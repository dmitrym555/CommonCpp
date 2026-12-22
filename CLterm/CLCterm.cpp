//
// Handman text editor & file manager project
// Created by Dmitry Melnik in 2025-2026
//

#include "CLCterm.h"

#include <cstring>
#include <format>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include "../KSUtils/KSUtil.h"

#include <csignal>
#include <sys/signalfd.h>


namespace {
    struct termios oldt;
    struct termios rawt; // Сохраняем raw-настройки для CLCresume()
    std::string frame_buf;

    int winch_fd = -1; // Дескриптор для отслеживания SIGWINCH

    void writeRaw(std::string_view data) {
        size_t total = 0;
        while (total < data.size()) {
            ssize_t written = ::write(STDOUT_FILENO, data.data() + total, data.size() - total);
            if (written <= 0) {
                break;
            }
            total += static_cast<size_t>(written);
        }
    }
} // namespace

CLCSize CLCgetSize() {
    winsize wsize{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &wsize) == 0 && wsize.ws_col > 0 && wsize.ws_row > 0) {
        return {static_cast<int>(wsize.ws_col), static_cast<int>(wsize.ws_row)};
    }
    return {80, 24};
}

void CLCmove(int col, int row) {
    frame_buf += std::format("\033[{};{}H", row + 1, col + 1);
}

void CLCsetColor(CLCColor fg, CLCColor bg, bool bold) {
    int fg_code = static_cast<int>(fg) + 30;
    int bg_code = static_cast<int>(bg) + 40;
    frame_buf += std::format("\033[{};{};{}m", bold ? 1 : 0, fg_code, bg_code);
}

void CLCsetColor256(uint8_t fg, uint8_t bg, bool bold) {
    frame_buf += std::format("\033[{};38;5;{};48;5;{}m", bold ? 1 : 0, fg, bg);
}

void CLCresetColor() {
    frame_buf += "\033[0m";
}

void CLCrefresh() {
    if (!frame_buf.empty()) {
        writeRaw(frame_buf);
        frame_buf.clear();
    }
}

void CLCprint(int col, int row, const char* str) {
    if (!str || str[0] == 0) {
        return;
    }
    CLCmove(col, row);
    frame_buf += str;
}

void CLCprint(int col, int row, const std::string& str) {
    if (str.empty()) {
        return;
    }
    CLCmove(col, row);
    frame_buf += str;
}


void CLCprint(const std::string& str, int pos, int len ) {
    if (str.empty()) {
        return;
    }
    for ( int iii=pos; (iii < (int)str.length()) && (iii < pos + len); ++iii ) {
        frame_buf += str[iii];
    }
}

void CLCprint(int col, int row, std::string_view str) {
    if (str.empty()) {
        return;
    }
    CLCmove(col, row);
    frame_buf += str;
}

void CLCreserve() {
    frame_buf += "\033[2J";
}

void CLCclear() {
    CLCSize sz = CLCgetSize();
    std::string empty_row(sz.cols, ' ');
    for (int row = 0; row < sz.rows; ++row) {
        CLCprint(0, row, empty_row);
    }
}

void CLCCursorShow(CLCCursorType type) {
    switch (type) {
        case CLCCursorType::hidden:
            frame_buf += "\033[?25l";
            break;
        default:
            frame_buf += "\033[?25h";
            break;
    }
}



int CLCInit() {
    tcgetattr(STDIN_FILENO, &oldt);
    rawt = oldt;
    rawt.c_iflag &= ~(IXON | ICRNL);
    rawt.c_lflag &= ~(ISIG | ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &rawt);

    // Перехватываем SIGWINCH через signalfd
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGWINCH);
    sigprocmask(SIG_BLOCK, &mask, nullptr);
    winch_fd = signalfd(-1, &mask, SFD_NONBLOCK | SFD_CLOEXEC);

    frame_buf.reserve(32768);
    //writeRaw("\033[?1049h\033[2J\033[H");
    writeRaw("\033[?1049h\033[?2004h\033[2J\033[H");

    return 0;
}

void CLCRestore() {
    if (winch_fd >= 0) {
        close(winch_fd);
        winch_fd = -1;
    }
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGWINCH);
    sigprocmask(SIG_UNBLOCK, &mask, nullptr);

    frame_buf.clear();
    //writeRaw("\033[0m\033[?25h\033[?1049l");
    writeRaw("\033[0m\033[?2004l\033[?25h\033[?1049l");

    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
}

void CLCsuspend() {
    // Разблокируем SIGWINCH, чтобы bash/zsh внутри Ctrl+O видел ресайз окна
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGWINCH);
    sigprocmask(SIG_UNBLOCK, &mask, nullptr);

    frame_buf.clear();
    // Сбрасываем цвета, показываем курсор и возвращаемся из альтернативного экрана
    writeRaw("\033[0m\033[?2004l\033[?25h\033[?1049l");
    //writeRaw("\033[0m\033[?25h\033[?1049l");
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &oldt);
}

void CLCresume() {
    // Снова блокируем SIGWINCH для signalfd и вычитываем накопившиеся события ресайза
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGWINCH);
    sigprocmask(SIG_BLOCK, &mask, nullptr);
    if (winch_fd >= 0) {
        struct signalfd_siginfo fdsi{};
        while (read(winch_fd, &fdsi, sizeof(fdsi)) > 0) {}
    }

    tcsetattr(STDIN_FILENO, TCSAFLUSH, &rawt);
    frame_buf.clear();
    // Возвращаемся на альтернативный экран, скрываем курсор и очищаем экран
    //writeRaw("\033[?1049h\033[?25l\033[2J\033[H");
    //writeRaw("\033[?1049h\033[?2004h\033[?25l\033[2J\033[H");
    writeRaw("\033[?1049h\033[?2004h\033[?1l\033[?25l\033[2J\033[H");
}

int fdWait(int fd, int timeout) {
    struct pollfd pfd;
    pfd.fd = fd;
    pfd.events = POLLIN;
    return poll(&pfd, 1, timeout);
}


int CLCGetKey(char* outbuf) {
    char buf[1024];
    std::memset(buf, 0, sizeof(buf));

    struct pollfd pfds[2];
    pfds[0].fd = STDIN_FILENO;
    pfds[0].events = POLLIN;
    pfds[1].fd = winch_fd;
    pfds[1].events = POLLIN;

    int nfds = (winch_fd >= 0) ? 2 : 1;
    if (poll(pfds, nfds, -1) <= 0) {
        return 0;
    }

    // Если изменился размер окна — вычитываем событие и возвращаем псевдоклавишу KEY_RESIZE
    if (nfds == 2 && (pfds[1].revents & POLLIN)) {
        struct signalfd_siginfo fdsi{};
        while (read(winch_fd, &fdsi, sizeof(fdsi)) > 0) {}

        // Упаковываем 4 байта KEY_RESIZE (0x5B, 'R', 'E', 'S') в outbuf
        outbuf[0] = 0x5B;
        outbuf[1] = 'R';
        outbuf[2] = 'E';
        outbuf[3] = 'S';
        return 4;
    }

    int i = 0;
    for (; fdWait(0, 1) == 1 && (i < static_cast<int>(sizeof(buf)) - 1); ++i) {
        ssize_t n = read(STDIN_FILENO, buf + i, 1);
        if (n <= 0) {
            break;
        }
    }

    if (i == 0) {
        return 0;
    }

    // Комбинации с Alt: терминал присылает ESC (0x1B) + символ (1 байт ASCII или 2 байта UTF-8)
    if (buf[0] == 27 && i >= 2) {
        if (i == 2 && (buf[1] == '\r' || buf[1] == '\n')) {
            outbuf[0] = 0x01; // Alt+Enter -> 0x010D
            outbuf[1] = 0x0D;
            return 2;
        }
        // Если после ESC идёт не '[' и не 'O' (не стрелка и не F1-F4), это Alt + символ!
        if (buf[1] != '[' && buf[1] != 'O' && i <= 4) {
            outbuf[0] = 0x01; // Маркер Alt
            std::memcpy(outbuf + 1, buf + 1, i - 1);
            return i; // Возвращаем 1 + длина символа (например, 0x0169 для Alt+i)
        }
    }

    int ext = ((i > 1) && (buf[0] == 27)) ? 1 : 0;
    std::memcpy(outbuf, buf + ext, i - ext);
    return i - ext;
}









