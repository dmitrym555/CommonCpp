#include "TuiDialog.h"

#include <algorithm>
#include "CLUtils.h"

#include "../Platform/Platform.h"

namespace {
    // Палитра диалогов (согласована с тёмно-серой темой панелей)
    constexpr uint8_t DLG_BG          = 238; // Фон окна диалога (#444444)
    constexpr uint8_t DLG_BORDER      = 250; // Рамка окна
    constexpr uint8_t DLG_TITLE_BG    = 242; // Заголовок диалога
    constexpr uint8_t DLG_SHADOW      = 233; // Тень окна

    constexpr uint8_t INPUT_BG        = 235; // Поле ввода (неактивное)
    constexpr uint8_t INPUT_BG_FOCUS  = 234; // Поле ввода (в фокусе)
    constexpr uint8_t CURSOR_BG       = 252; // Курсор в поле ввода
    constexpr uint8_t CURSOR_FG       = 233;
    constexpr uint8_t INITED_BG       = 245; //

    constexpr uint8_t BTN_BG          = 240;
    constexpr uint8_t BTN_BG_FOCUS    = 222; // Активная кнопка (мягкий жёлтый акцент)
    constexpr uint8_t BTN_FG_FOCUS    = 233;


} // namespace

using namespace tui;


//
// ======================== TuiLabel ========================
//
void TuiLabel::render(int dialog_x, int dialog_y, bool /*focused*/)
{
    CLCsetColor256(252, DLG_BG, false);
    CLCprint(dialog_x + x_, dialog_y + y_, utf8Fit(text_, w_));
}



//
// ======================== TuiInput ========================
//
namespace {
    // Цвета TuiInput (согласованы с общей палитрой диалогов)
    constexpr uint8_t SEL_BG          = 31;  // Фон выделенного текста (спокойный сине-бирюзовый)
    constexpr uint8_t SEL_FG          = 255; // Ярко-белый текст в выделении
} // namespace

TuiInput::TuiInput(int x, int y, int w, std::string initial)
    : TuiWidget(x, y, w, 1, true), text_(std::move(initial))
{
    cursor_byte_ = text_.size();
    // Если передан начальный текст — сразу выделяем его целиком
    sel_anchor_byte_ = text_.empty() ? cursor_byte_ : 0;
}

void TuiInput::setText(std::string text, bool select_all)
{
    text_ = std::move(text);
    cursor_byte_ = text_.size();
    sel_anchor_byte_ = (select_all && !text_.empty()) ? 0 : cursor_byte_;
    scroll_chars_ = 0;
}

void TuiInput::selectAll()
{
    sel_anchor_byte_ = 0;
    cursor_byte_ = text_.size();
}

std::pair<size_t, size_t> TuiInput::selectionRange() const
{
    if (sel_anchor_byte_ <= cursor_byte_) {
        return {sel_anchor_byte_, cursor_byte_};
    }
    return {cursor_byte_, sel_anchor_byte_};
}

bool TuiInput::deleteSelection()
{
    if (!hasSelection()) {
        return false;
    }
    auto [start, end] = selectionRange();
    text_.erase(start, end - start);
    cursor_byte_ = start;
    sel_anchor_byte_ = start;
    return true;
}

size_t TuiInput::prevUtf8Byte(size_t pos) const
{
    if (pos == 0) return 0;
    --pos;
    while (pos > 0 && (static_cast<unsigned char>(text_[pos]) & 0xC0) == 0x80) {
        --pos;
    }
    return pos;
}

size_t TuiInput::nextUtf8Byte(size_t pos) const
{
    if (pos >= text_.size()) return text_.size();
    size_t cb = utf8CharBytes(static_cast<unsigned char>(text_[pos]));
    return std::min(text_.size(), pos + cb);
}

void TuiInput::insertPastedText(std::string_view raw_text, size_t max_chars)
{
    constexpr std::string_view paste_start = "[200~";
    constexpr std::string_view paste_end   = "[201~";

    if (raw_text.starts_with(paste_start)) {
        raw_text.remove_prefix(paste_start.size());
    }
    if (size_t end_pos = raw_text.find(paste_end); end_pos != std::string_view::npos) {
        raw_text = raw_text.substr(0, end_pos);
    }

    std::string clean;
    clean.reserve(std::min<size_t>(raw_text.size(), max_chars * 4));

    size_t added_chars = 0;
    size_t i = 0;

    while (i < raw_text.size() && added_chars < max_chars) {
        unsigned char c = static_cast<unsigned char>(raw_text[i]);
        if (c < 32 || c == 0x7F) {
            ++i;
            continue;
        }
        size_t cb = utf8CharBytes(c);
        if (i + cb > raw_text.size()) {
            break;
        }
        clean.append(raw_text.substr(i, cb));
        i += cb;
        ++added_chars;
    }

    // Если перед вставкой был выделен блок — удаляем его
    deleteSelection();

    if (!clean.empty()) {
        text_.insert(cursor_byte_, clean);
        cursor_byte_ += clean.size();
        sel_anchor_byte_ = cursor_byte_;
    }
}

void TuiInput::render(int dialog_x, int dialog_y, bool focused)
{
    uint8_t base_bg = focused ? INPUT_BG_FOCUS : INPUT_BG;

    // 1. Вычисляем позицию курсора в символах UTF-8 и корректируем горизонтальный скролл
    size_t cursor_char = utf8Len(std::string_view(text_).substr(0, cursor_byte_));
    if (cursor_char < scroll_chars_) {
        scroll_chars_ = cursor_char;
    } else if (cursor_char >= scroll_chars_ + static_cast<size_t>(w_)) {
        scroll_chars_ = cursor_char - static_cast<size_t>(w_) + 1;
    }

    // 2. Находим байтовое смещение первого видимого символа
    size_t byte_pos = 0;
    size_t skipped = 0;
    while (byte_pos < text_.size() && skipped < scroll_chars_) {
        byte_pos = nextUtf8Byte(byte_pos);
        ++skipped;
    }

    auto [sel_start, sel_end] = selectionRange();
    bool has_sel = (sel_start < sel_end);

    // 3. Посимвольно отрисовываем видимую область шириной w_
    for (int col = 0; col < w_; ++col) {
        std::string ch = " ";
        bool in_selection = false;
        bool is_cursor_cell = focused && (scroll_chars_ + static_cast<size_t>(col) == cursor_char);

        if (byte_pos < text_.size()) {
            size_t next_pos = nextUtf8Byte(byte_pos);
            ch = text_.substr(byte_pos, next_pos - byte_pos);
            if (has_sel && byte_pos >= sel_start && byte_pos < sel_end) {
                in_selection = true;
            }
            byte_pos = next_pos;
        }

        if (is_cursor_cell) {
            CLCsetColor256(CURSOR_FG, CURSOR_BG, true);
        } else if (in_selection) {
            CLCsetColor256(SEL_FG, SEL_BG, focused);
        } else {
            CLCsetColor256(255, base_bg, false);
        }

        CLCprint(dialog_x + x_ + col, dialog_y + y_, ch);
    }
}

bool TuiInput::handleKey(uint64_t key, const char* raw_buf, int raw_len)
{
    switch (key) {
        // --- Навигация БЕЗ Shift: снимает выделение и переводит в обычный режим ---
        case KEY_LEFT:
            if (hasSelection()) {
                auto [start, end] = selectionRange();
                cursor_byte_ = start;
                clearSelection();
            } else {
                cursor_byte_ = prevUtf8Byte(cursor_byte_);
                clearSelection();
            }
            return true;

        case KEY_RIGHT:
            if (hasSelection()) {
                auto [start, end] = selectionRange();
                cursor_byte_ = end;
                clearSelection();
            } else {
                cursor_byte_ = nextUtf8Byte(cursor_byte_);
                clearSelection();
            }
            return true;

        case KEY_HOME:
            cursor_byte_ = 0;
            clearSelection();
            return true;

        case KEY_END:
            cursor_byte_ = text_.size();
            clearSelection();
            return true;

        // --- Навигация С Shift: расширяет/сужает выделение от sel_anchor_byte_ ---
        case SHIFT_LEFT:
            cursor_byte_ = prevUtf8Byte(cursor_byte_);
            return true;

        case SHIFT_RIGHT:
            cursor_byte_ = nextUtf8Byte(cursor_byte_);
            return true;

        case SHIFT_HOME:
            cursor_byte_ = 0;
            return true;

        case SHIFT_END:
            cursor_byte_ = text_.size();
            return true;

        // --- Выделить всё по Ctrl+A ---
        case CTRL_A:
            selectAll();
            return true;

        // --- Удаление по Backspace / Delete / Esc ---
        case KEY_BACKSPACE:
        case 0x08:
            if (!deleteSelection() && cursor_byte_ > 0) {
                size_t prev = prevUtf8Byte(cursor_byte_);
                text_.erase(prev, cursor_byte_ - prev);
                cursor_byte_ = prev;
                clearSelection();
            }
            return true;

        case KEY_DELETE:
            if (!deleteSelection() && cursor_byte_ < text_.size()) {
                size_t next = nextUtf8Byte(cursor_byte_);
                text_.erase(cursor_byte_, next - cursor_byte_);
                clearSelection();
            }
            return true;

        case KEY_ESC:
            // Если есть выделенный блок (в том числе начальный текст) — удаляем его;
            // если выделения нет — возвращаем false, чтобы TuiDialog закрыл окно по Esc
            if (deleteSelection()) {
                return true;
            }
            return false;

        // --- Вставка из буфера обмена ---
        case CTRL_V:
        case SHIFT_INS:
        case 0x5B323B327E: {
            std::string clip = xclipGet();
            if (!clip.empty()) {
                insertPastedText(clip, 20);
            }
            return true;
        }

        // --- Печатные символы и Bracketed Paste ---
        default: {
            if (!raw_buf || raw_len <= 0) {
                return false;
            }
            std::string_view sv(raw_buf, static_cast<size_t>(raw_len));

            if (sv.starts_with("[200~")) {
                insertPastedText(sv, 20);
                return true;
            }

            if (isPrintableInput(raw_buf, raw_len)) {
                deleteSelection();
                text_.insert(cursor_byte_, raw_buf, static_cast<size_t>(raw_len));
                cursor_byte_ += static_cast<size_t>(raw_len);
                clearSelection();
                return true;
            }
            return false;
        }
    }
}


//
// ======================== TuiCheckBox ========================
//
void TuiCheckBox::render(int dialog_x, int dialog_y, bool focused) {
    if (focused) {
        CLCsetColor256(255, 240, true);
    } else {
        CLCsetColor256(250, DLG_BG, false);
    }
    std::string str = std::string(checked_ ? "[x] " : "[ ] ") + label_;
    CLCprint(dialog_x + x_, dialog_y + y_, utf8Fit(str, w_));
}

bool TuiCheckBox::handleKey(uint64_t key, const char* /*raw_buf*/, int /*raw_len*/) {
    if (key == ' ') {
        checked_ = !checked_;
        return true;
    }
    return false;
}



//
// ======================== TuiButton ========================
//
void TuiButton::render(int dialog_x, int dialog_y, bool focused) {
    if (focused) {
        CLCsetColor256(BTN_FG_FOCUS, BTN_BG_FOCUS, true);
    } else {
        CLCsetColor256(252, BTN_BG, false);
    }
    CLCprint(dialog_x + x_, dialog_y + y_, "[ " + label_ + " ]");
}

bool TuiButton::handleKey(uint64_t key, const char* /*raw_buf*/, int /*raw_len*/) {
    if (key == KEY_ENTER || key == KEY_RETURN || key == ' ') {
        if (on_click_) on_click_();
        return true;
    }
    return false;
}



//
// ======================== TuiListBox ========================
//
void TuiListBox::setItems(std::vector<std::string> items) {
    items_ = std::move(items);
    selected_ = 0;
    scroll_ = 0;
}

void TuiListBox::render(int dialog_x, int dialog_y, bool focused) {
    if (selected_ < scroll_) {
        scroll_ = selected_;
    } else if (selected_ >= scroll_ + h_) {
        scroll_ = selected_ - h_ + 1;
    }

    for (int row = 0; row < h_; ++row) {
        int idx = scroll_ + row;
        if (idx < static_cast<int>(items_.size())) {
            bool is_sel = (idx == selected_);
            if (is_sel && focused) {
                CLCsetColor256(255, 241, true);
            } else if (is_sel) {
                CLCsetColor256(252, 239, false);
            } else {
                CLCsetColor256(250, INPUT_BG, false);
            }
            CLCprint(dialog_x + x_, dialog_y + y_ + row, utf8Fit(items_[idx], w_));
        } else {
            CLCsetColor256(245, INPUT_BG, false);
            CLCprint(dialog_x + x_, dialog_y + y_ + row, std::string(w_, ' '));
        }
    }
}

bool TuiListBox::handleKey(uint64_t key, const char* /*raw_buf*/, int /*raw_len*/) {
    if (items_.empty()) return false;

    switch (key) {
        case KEY_UP:
            if (selected_ > 0) --selected_;
            return true;
        case KEY_DOWN:
            if (selected_ + 1 < static_cast<int>(items_.size())) ++selected_;
            return true;
        case KEY_PGUP:
            selected_ = std::max(0, selected_ - std::max(1, h_ - 1));
            return true;
        case KEY_PGDOWN:
            selected_ = std::min(static_cast<int>(items_.size()) - 1, selected_ + std::max(1, h_ - 1));
            return true;
        case KEY_HOME:
            selected_ = 0;
            return true;
        case KEY_END:
            selected_ = static_cast<int>(items_.size()) - 1;
            return true;
        case KEY_RETURN:
            if (on_activate_) on_activate_(selected_);
            return true;
        default:
            return false;
    }
}



//
// ======================== TuiDialog ========================
//
TuiDialog::TuiDialog(std::string title, int width, int height)
    : title_(std::move(title)), width_(width), height_(height) {}

void TuiDialog::close(int result_code) {
    result_ = result_code;
    running_ = false;
}

void TuiDialog::focusFirst() {
    for (int i = 0; i < static_cast<int>(widgets_.size()); ++i) {
        if (widgets_[i]->isFocusable()) {
            focus_idx_ = i;
            return;
        }
    }
    focus_idx_ = -1;
}

void TuiDialog::focusNext() {
    if (widgets_.empty()) return;
    int count = static_cast<int>(widgets_.size());
    for (int step = 1; step <= count; ++step) {
        int next = (focus_idx_ + step) % count;
        if (widgets_[next]->isFocusable()) {
            focus_idx_ = next;
            return;
        }
    }
}

void TuiDialog::focusPrev() {
    if (widgets_.empty()) return;
    int count = static_cast<int>(widgets_.size());
    for (int step = 1; step <= count; ++step) {
        int prev = (focus_idx_ - step + count) % count;
        if (widgets_[prev]->isFocusable()) {
            focus_idx_ = prev;
            return;
        }
    }
}

void TuiDialog::focusWidget(TuiWidget* target) {
    if (!target || !target->isFocusable()) return;

    for (size_t i = 0; i < widgets_.size(); ++i) {
        if (widgets_[i].get() == target) { // или widgets_[i] == target, если сырой указатель
            focus_idx_ = static_cast<int>(i);
            return;
        }
    }
}


void TuiDialog::renderFull() {
    if (bg_renderer_) {
        bg_renderer_();
    }

    CLCSize sz = CLCgetSize();
    int w = std::min(width_, std::max(10, sz.cols - 2));
    int h = std::min(height_, std::max(5, sz.rows - 2));
    int dx = std::max(0, (sz.cols - w) / 2);
    int dy = std::max(0, (sz.rows - h) / 2);

    // 1. Тень справа и снизу
    CLCsetColor256(240, DLG_SHADOW, false);
    for (int r = 1; r <= h; ++r) {
        if (dy + r < sz.rows && dx + w < sz.cols) {
            CLCprint(dx + w, dy + r, "  ");
        }
    }
    if (dy + h < sz.rows && dx + 2 < sz.cols) {
        int shadow_w = std::min(w, sz.cols - (dx + 2));
        CLCprint(dx + 2, dy + h, std::string(shadow_w, ' '));
    }

    // 2. Фон и двойная рамка окна
    CLCsetColor256(DLG_BORDER, DLG_BG, false);
    std::string top = "╔";
    for (int i = 0; i < w - 2; ++i) top += "═";
    top += "╗";
    CLCprint(dx, dy, top);

    std::string mid = "║" + std::string(w - 2, ' ') + "║";
    for (int r = 1; r < h - 1; ++r) {
        CLCprint(dx, dy + r, mid);
    }

    std::string bot = "╚";
    for (int i = 0; i < w - 2; ++i) bot += "═";
    bot += "╝";
    CLCprint(dx, dy + h - 1, bot);

    // 3. Заголовок
    if (!title_.empty() && w > 6) {
        std::string t = " " + title_ + " ";
        std::string fit_t = utf8Fit(t, std::min<size_t>(utf8Len(t), w - 4));
        int tx = dx + (w - static_cast<int>(utf8Len(fit_t))) / 2;
        CLCsetColor256(255, DLG_TITLE_BG, true);
        CLCprint(tx, dy, fit_t);
    }

    // 4. Контролы
    for (int i = 0; i < static_cast<int>(widgets_.size()); ++i) {
        widgets_[i]->render(dx, dy, i == focus_idx_);
    }

    CLCresetColor();
    CLCrefresh();
}

void TuiDialog::renderWidgets() {
    CLCSize sz = CLCgetSize();
    int w = std::min(width_, std::max(10, sz.cols - 2));
    int h = std::min(height_, std::max(5, sz.rows - 2));
    int dx = std::max(0, (sz.cols - w) / 2);
    int dy = std::max(0, (sz.rows - h) / 2);

    for (int i = 0; i < static_cast<int>(widgets_.size()); ++i) {
        widgets_[i]->render(dx, dy, i == focus_idx_);
    }

    CLCresetColor();
    CLCrefresh();
}

int TuiDialog::exec() {
    focusFirst();
    running_ = true;
    result_ = 0;

    renderFull(); // Рисуем фон и рамку ОДИН раз при открытии диалога

    char buf[1024];
    while (running_) {
        int len = CLCGetKey(buf);
        if (len <= 0) continue;

        uint64_t key = packRawKey(buf, len);

        if (key == KEY_RESIZE) {
            CLCreserve();
            renderFull(); // Полная перерисовка только при изменении размера окна
            continue;
        }
        if (key == KEY_ESC || key == KEY_F10) {
            close(0);
            break;
        }
        if (key == KEY_TAB) {
            focusNext();
            renderWidgets(); // Обновляем только виджеты — никакого флика фона!
            continue;
        }
        if (key == KEY_SHIFT_TAB) {
            focusPrev();
            renderWidgets();
            continue;
        }

        // Сначала отдаём клавишу текущему контролу в фокусе
        bool handled = false;
        if (focus_idx_ >= 0 && focus_idx_ < static_cast<int>(widgets_.size())) {
            handled = widgets_[focus_idx_]->processKey(key, buf, len);
        }

        // Если Enter не перехвачен контролом — срабатывает первая кнопка по умолчанию
        if (!handled && (key == KEY_ENTER || key == KEY_RETURN)) {
            for (auto& w : widgets_) {
                if (auto* btn = dynamic_cast<TuiButton*>(w.get())) {
                    btn->handleKey(key, buf, len);
                    break;
                }
            }
        }

        if (running_) {
            renderWidgets(); // После ввода текста или клика по кнопке обновляем только контролы
        }
    }
    return result_;
}


