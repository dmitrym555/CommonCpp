#ifndef TUIUTILS_H
#define TUIUTILS_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <filesystem>

namespace tui {


// Форматирование времени модификации файла:
// compact = true  -> "17.12 12:11" (если текущий год) или "17.12.2025" (для прошлых лет) — удобно для колонки в панели
// compact = false -> "17.12.2026 12:11:05" — удобно для строки статуса внизу панели
std::string formatFileTime(std::filesystem::file_time_type ftime, bool compact = true);


bool isBinaryFile(std::ifstream& file);

// Форматирование размера файла в читаемый вид (B, K, M, G, T)
std::string formatFileSize(uintmax_t bytes, bool si_units = false);


// --- Работа с UTF-8 ---

size_t utf8Len(std::string_view s);
std::string utf8Fit(std::string_view s, size_t width);
// Количество байт в UTF-8 символе по его первому байту
size_t utf8CharBytes(unsigned char lead);

// Длина UTF-8 строки в символах (кодовых точках)
size_t utf8Length(std::string_view s);

// Преобразование байтового смещения в 1-based номер столбца (в символах UTF-8)
int byteOffsetToUtf8Col(std::string_view line, size_t byte_pos);

// Обрезка UTF-8 строки до target_width символов (с опциональным символом усечения '~')
// и дополнение пробелами справа до точной ширины target_width
std::string utf8PadOrTruncate(std::string_view s, size_t target_width, bool show_ellipsis = true);

// Приведение ASCII и кириллицы UTF-8 к нижнему регистру
std::string toLowerUtf8(std::string_view s);

// Удаление начальных пробелов, табуляций и \r
std::string trimLeft(std::string_view s);

// --- Работа с сырым вводом клавиатуры ---

// Упаковка сырых байт из CLCGetKey в uint64_t
uint64_t packRawKey(const char* buf, int len);

// Проверка, является ли ввод печатным ASCII или многобайтовым UTF-8 символом (а не escape-кодом)
bool isPrintableInput(const char* raw_buf, int raw_len);

std::string rawKeyToHex(const char* raw_buf, int raw_len);

} // namespace tui

#endif // TUIUTILS_H

