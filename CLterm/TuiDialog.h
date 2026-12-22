#ifndef TUIDIALOG_H
#define TUIDIALOG_H

#include "CLCterm.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class TuiDialog;


//
//
//
class TuiWidget {
public:
    using KeyHook = std::function<bool(uint64_t key, const char* raw_buf, int raw_len)>;

    TuiWidget(int x, int y, int w, int h, bool focusable = true)
        : x_(x), y_(y), w_(w), h_(h), focusable_(focusable) {}
    virtual ~TuiWidget() = default;

    bool isFocusable() const { return focusable_; }
    virtual void render(int dialog_x, int dialog_y, bool focused) = 0;

    // Сначала проверяем пользовательский перехватчик, затем стандартную логику виджета
    bool processKey(uint64_t key, const char* raw_buf, int raw_len) {
        if (on_key_ && on_key_(key, raw_buf, raw_len)) {
            return true;
        }
        return handleKey(key, raw_buf, raw_len);
    }

    void setOnKey(KeyHook hook) { on_key_ = std::move(hook); }
    virtual bool handleKey(uint64_t key, const char* raw_buf, int raw_len) { return false; }
    void setBounds(int x, int y, int w, int h) { x_ = x; y_ = y; w_ = w; h_ = h; }

protected:
    int x_ = 0;
    int y_ = 0;
    int w_ = 10;
    int h_ = 1;
    bool focusable_ = true;
    KeyHook on_key_;
};



//
//
//
class TuiLabel : public TuiWidget {
public:
    TuiLabel(int x, int y, int w, std::string text)
        : TuiWidget(x, y, w, 1, false), text_(std::move(text)) {}

    void setText(std::string text) { text_ = std::move(text); }
    void render(int dialog_x, int dialog_y, bool focused) override;

private:
    std::string text_;
};



//
//
//
class TuiInput : public TuiWidget {
public:
    TuiInput(int x, int y, int w, std::string initial = "");

    const std::string& text() const { return text_; }
    void setText(std::string text, bool select_all = true);

    bool hasSelection() const { return sel_anchor_byte_ != cursor_byte_; }
    void clearSelection() { sel_anchor_byte_ = cursor_byte_; }
    void selectAll();

    void insertPastedText(std::string_view raw_text, size_t max_chars = 20);

    void render(int dialog_x, int dialog_y, bool focused) override;
    bool handleKey(uint64_t key, const char* raw_buf, int raw_len) override;

private:
    std::string text_;
    size_t cursor_byte_ = 0;     // Текущая позиция курсора в байтах UTF-8
    size_t sel_anchor_byte_ = 0; // Опорная точка выделения в байтах (если == cursor_byte_, выделения нет)
    size_t scroll_chars_ = 0;

    std::pair<size_t, size_t> selectionRange() const;
    bool deleteSelection();

    size_t prevUtf8Byte(size_t pos) const;
    size_t nextUtf8Byte(size_t pos) const;
};


//
//
//
class TuiCheckBox : public TuiWidget {
public:
    TuiCheckBox(int x, int y, int w, std::string label, bool checked = false)
        : TuiWidget(x, y, w, 1, true), label_(std::move(label)), checked_(checked) {}

    bool isChecked() const { return checked_; }
    void render(int dialog_x, int dialog_y, bool focused) override;
    bool handleKey(uint64_t key, const char* raw_buf, int raw_len) override;

private:
    std::string label_;
    bool checked_ = false;
};


//
//
//
class TuiButton : public TuiWidget {
public:
    using Action = std::function<void()>;

    TuiButton(int x, int y, std::string label, Action on_click = nullptr)
        : TuiWidget(x, y, static_cast<int>(label.size()) + 4, 1, true),
          label_(std::move(label)),
          on_click_(std::move(on_click)) {}

    void render(int dialog_x, int dialog_y, bool focused) override;
    bool handleKey(uint64_t key, const char* raw_buf, int raw_len) override;

private:
    std::string label_;
    Action on_click_;
};




//
//
//
class TuiListBox : public TuiWidget {
public:
    using SelectAction = std::function<void(int index)>;

    TuiListBox(int x, int y, int w, int h, SelectAction on_activate = nullptr)
        : TuiWidget(x, y, w, h, true), on_activate_(std::move(on_activate)) {}

    void setItems(std::vector<std::string> items);
    int selectedIndex() const { return selected_; }

    void render(int dialog_x, int dialog_y, bool focused) override;
    bool handleKey(uint64_t key, const char* raw_buf, int raw_len) override;

private:
    std::vector<std::string> items_;
    int selected_ = 0;
    int scroll_ = 0;
    SelectAction on_activate_;
};



//
//
//
class TuiDialog {
public:
    using BackgroundRenderer = std::function<void()>;

    TuiDialog(std::string title, int width, int height);

    template <typename T, typename... Args>
    T* addWidget(Args&&... args) {
        auto ptr = std::make_unique<T>(std::forward<Args>(args)...);
        T* raw = ptr.get();
        widgets_.push_back(std::move(ptr));
        return raw;
    }

    void setBackgroundRenderer(BackgroundRenderer bg) { bg_renderer_ = std::move(bg); }
    void close(int result_code = 0);

    // Модальный цикл диалога: возвращает код результата (0 — отмена/Esc, >0 — подтверждение)
    int exec();
    void focusWidget(TuiWidget* target);
    void renderFull();    // Полная отрисовка: фон + тень + рамка + все виджеты


private:
    std::string title_;
    int width_ = 50;
    int height_ = 12;
    int focus_idx_ = -1;
    bool running_ = false;
    int result_ = 0;

    std::vector<std::unique_ptr<TuiWidget>> widgets_;
    BackgroundRenderer bg_renderer_;

    void focusFirst();
    void focusNext();
    void focusPrev();

    void render();

    void renderWidgets(); // Быстрая перерисовка только контролов внутри окна

};

#endif // TUIDIALOG_H








