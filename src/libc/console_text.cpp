// The console's functions that print and read text. They do not ask for the language of the system (a comma in "0,5", the Turkish i), "l" means
// 32 bits everywhere, and numbers come out as on the console, whose library is neither exact nor correctly rounded:
// - Game__Atof computes in single precision, after Tcl 8.4 compat/strtod.c (licence: licence_tcl.txt). atof("0.007") is not the float nearest to 0.007.
// - FormatFloat is SN's fftoa, after emoose/re4 (CC0).
// The other functions follow what newlib 1.8.2 does, in code of this project. tests/libc compares all of them with the translated program.
#include "game_libc.h"
#include <cmath>
#include <limits>
#include <stdint.h>

namespace {
bool IsSpace(int c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
bool IsDigit(int c) { return c >= '0' && c <= '9'; }
// Letters beyond ASCII stay as they are.
int Lower(int c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; }

// A number in base 2 to 16 as strtol and strtoul read it, with the console's 32-bit long.
S32 ReadInteger(const char* text, unsigned base, bool isSigned)
{
    while (IsSpace(*text)) text++;
    const bool negative = *text == '-';
    if (*text == '-' || *text == '+') text++;
    if (base == 16 && text[0] == '0' && Lower(text[1]) == 'x') text += 2;
    const uint64_t limit = !isSigned ? 0xFFFFFFFFu : negative ? 0x80000000u : 0x7FFFFFFFu;
    uint64_t value = 0;
    bool tooLarge = false;
    for (;; text++) {
        const int c = Lower(*text);
        const unsigned digit = IsDigit(c) ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : 99;
        if (digit >= base) break;
        value = value * base + digit;
        if (value > limit) { tooLarge = true; value = limit; }
    }
    if (tooLarge && !isSigned) return -1;
    return (S32)(negative ? 0 - (U32)value : (U32)value);
}

// ---- Printing ----
struct Writer {
    char* at;
    size_t space;                                                       // with the zero at the end
    int count = 0;
    void Put(char c) { if (space > 1) { *at++ = c; space--; } count++; }
    void Fill(int n, char c) { while (n-- > 0) Put(c); }
};

constexpr int kMaxPrecision = 200;      // the game asks for 6 at most

// Rounds the digits text[0] to text[last] by the last one, which becomes 0. False: the first one was a 9, all are 0 now and a 1 belongs in front.
bool RoundDigits(char* text, int last)
{
    if (last < 0 || text[last] <= '4') return true;
    int i = last;
    do text[i--] = '0';
    while (i > 0 && text[i] == '9');
    if (i < 0) return true;
    if (text[i] == '9') return false;
    text[i]++;
    return true;
}

// The text of a value for %f (kind 'f') and %e (kind 'e' or 'E'). strip: without zeros at the end, for %g. A minus is not in the text.
const char* FormatFloat(char* text, double value, int precision, char kind, bool strip, char* sign)
{
    if (std::isnan(value)) return "NaN";
    if (std::isinf(value)) return value < 0 ? "-Inf" : "Inf";
    if (value < 0.0) { *sign = '-'; value = -value; }

    int digits = precision, n = 0;
    if (value >= 1.0) {
        double whole = std::floor(value);
        value -= whole;
        while (n <= 162) {
            const int digit = (int)std::fmod(whole, 10.0);
            text[n++] = '0' + digit;
            whole = (whole - digit) / 10.0;
            if (!(whole >= 1.0)) break;
        }
        for (int i = 0, j = n - 1; i < j; i++, j--) { const char c = text[i]; text[i] = text[j]; text[j] = c; }
    }
    int exponent = n;
    if (exponent == 0) {
        if (kind == 'f') text[n++] = '0';
        else {
            if (value != 0.0) {
                value *= 10.0;
                for (; value < 1.0 && exponent > -1021; exponent--) value *= 10.0;
                exponent--;
            }
            if (value >= 1.0) { digits = precision + 1; value /= 10.0; }
        }
    }
    int last = exponent < 0 ? digits : kind == 'f' ? digits + (exponent > 0 ? exponent : 1) : digits + 1;

    double error = 5.5511151231257827e-17;
    int digit;
    for (;;) {
        value *= 10.0;
        digit = (int)value;
        error *= 10.0;
        value -= digit;
        if (!(n < last && value >= error && value <= 1.0 - error)) break;
        text[n++] = '0' + digit;
    }
    if (value >= 0.5) digit++;                                          // may be 10, which counts as a digit above 4 below
    text[n++] = '0' + digit;
    while (n <= last) text[n++] = '0';
    if (!RoundDigits(text, last)) { text[0] = '1'; last++; exponent++; }

    if (precision) {
        const int point = kind == 'f' && exponent > 0 ? exponent : 1;
        for (int i = last; i > point; i--) text[i] = text[i - 1];
        text[point] = '.';
    } else last--;
    if (strip) {
        while (last && text[last] == '0') last--;
        if (text[last] == '.') last--;
    }
    if (kind != 'f') {
        text[++last] = kind;
        text[++last] = exponent >= 0 ? '+' : '-';
        if (exponent > 0) exponent--;
        else exponent = -exponent;
        if (exponent >= 100) text[++last] = '0' + exponent / 100;
        text[++last] = '0' + exponent / 10 % 10;
        text[++last] = '0' + exponent % 10;
    }
    text[last + 1] = 0;
    return text;
}

// Whether %g writes the value like %e.
bool NeedsExponent(double value, int precision)
{
    if (value == 0.0) return 1.0 >= precision;
    double limit = 1.0;
    for (int i = 0; i < precision; i++) limit *= 10.0;
    return std::fabs(value) < 1.0e-4 || std::fabs(value) >= limit;
}

constexpr size_t kAnySize = ~(size_t)0;

// Returns the length of the whole text, also when it does not fit.
int Print(char* to, size_t size, const char* format, va_list args)
{
    Writer out{to, size};
    for (;;) {
        while (*format && *format != '%') out.Put(*format++);
        if (!*format++) break;

        bool left = false, zeros = false, alternate = false, isShort = false, isLongLong = false;
        int width = 0, precision = -1;
        char sign = 0;
        char c;
        for (;;) {                                                      // flags, sizes and numbers in any order, as the console takes them
            c = *format++;
            if (c == ' ') { if (!sign) sign = ' '; }
            else if (c == '+') sign = '+';
            else if (c == '#') alternate = true;
            else if (c == '-') left = true;
            else if (c == '0') zeros = true;
            else if (c == 'h') isShort = true;
            else if (c == 'l') { if (*format == 'l') { format++; isLongLong = true; } }
            else if (c == 'q') isLongLong = true;
            else if (c == '*') { width = va_arg(args, int); if (width < 0) { width = -width; left = true; } }
            else if (IsDigit(c)) { for (width = c - '0'; IsDigit(*format); format++) width = width * 10 + *format - '0'; }
            else if (c == '.') {
                if (*format == '*') { format++; precision = va_arg(args, int); }
                else for (precision = 0; IsDigit(*format); format++) precision = precision * 10 + *format - '0';
                if (precision < 0) precision = -1;
            } else if (c != 'L') break;
        }
        if (!c) break;

        char buffer[512];
        const char* text = buffer;
        const char* prefix = "";
        int size = 0, leadingZeros = 0;
        unsigned long long value = 0;
        unsigned base = 0;
        switch (c) {
        case 'c': buffer[0] = (char)va_arg(args, int); size = 1; sign = 0; break;
        case 's': {
            text = va_arg(args, const char*);
            if (!text) text = "(null)";
            while ((precision < 0 || size < precision) && text[size]) size++;
            sign = 0;
            break;
        }
        case 'd': case 'D': case 'i': {
            const long long number = isLongLong ? va_arg(args, long long) : isShort ? (short)va_arg(args, int) : va_arg(args, int);
            if (number < 0) sign = '-';
            value = number < 0 ? 0ull - (unsigned long long)number : (unsigned long long)number;
            base = 10;
            break;
        }
        case 'u': case 'U': case 'o': case 'O': case 'x': case 'X':
            value = isLongLong ? va_arg(args, unsigned long long) : isShort ? (unsigned short)va_arg(args, int) : va_arg(args, unsigned);
            base = c == 'u' || c == 'U' ? 10 : c == 'o' || c == 'O' ? 8 : 16;
            sign = 0;
            if (alternate && value && base == 16) prefix = c == 'x' ? "0x" : "0X";
            break;
        case 'p': value = (uintptr_t)va_arg(args, void*); base = 16; sign = 0; prefix = "0x"; break;
        case 'e': case 'E': case 'f': case 'g': case 'G': {
            const double number = va_arg(args, double);
            if (precision < 0) precision = 6;
            if (precision > kMaxPrecision) precision = kMaxPrecision;
            bool strip = false;
            char kind = c;
            if (c == 'g' || c == 'G') {
                kind = !NeedsExponent(number, precision) ? 'f' : c == 'g' ? 'e' : 'E';
                strip = !alternate;
            }
            if (alternate && precision == 0) precision = 1;
            text = FormatFloat(buffer, number, precision, kind, strip, &sign);
            while (text[size]) size++;
            break;
        }
        default: buffer[0] = c; size = 1; sign = 0; break;             // "%%", and any letter without a meaning
        }
        if (base) {
            char* first = buffer + sizeof(buffer);
            if (value || precision)
                do *--first = (c == 'X' ? "0123456789ABCDEF" : "0123456789abcdef")[value % base];
                while (value /= base);
            if (base == 8 && alternate && first != buffer + sizeof(buffer) && *first != '0') *--first = '0';
            text = first;
            size = (int)(buffer + sizeof(buffer) - first);
            if (precision >= 0) zeros = false;
            leadingZeros = precision > size ? precision - size : 0;
        }

        const int padding = width - size - leadingZeros - (sign ? 1 : *prefix ? 2 : 0);
        if (!left && !zeros) out.Fill(padding, ' ');
        if (sign) out.Put(sign);
        else while (*prefix) out.Put(*prefix++);
        if (!left && zeros) out.Fill(padding, '0');
        out.Fill(leadingZeros, '0');
        for (int i = 0; i < size; i++) out.Put(text[i]);
        if (left) out.Fill(padding, ' ');
    }
    if (size) *out.at = 0;
    return out.count;
}

// ---- Reading ----
// Copies the longest start of text that looks like a number into to, at most size characters. Returns its length, 0 if it is none.
int TakeInteger(const char* text, int size, unsigned base, char* to)
{
    int n = 0, digits = 0;
    if (n < size && (text[n] == '-' || text[n] == '+')) n++;
    if (base == 16 && n == 0 && size > 1 && text[0] == '0' && Lower(text[1]) == 'x') { n = 2; digits = 1; }   // no 0x behind a sign, as on the console
    const int start = n;
    for (; n < size; n++, digits++) {
        const int c = Lower(text[n]);
        const unsigned digit = IsDigit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 99;
        if (digit >= base) break;
    }
    if (!digits) return 0;
    if (base == 16 && start == 2 && n == 2) n = 1;                      // "0x" alone is a 0
    for (int i = 0; i < n; i++) to[i] = text[i];
    to[n] = 0;
    return n;
}

int TakeFloat(const char* text, int size, char* to)
{
    int n = 0, digits = 0;
    if (n < size && (text[n] == '-' || text[n] == '+')) n++;
    for (; n < size && IsDigit(text[n]); n++) digits++;
    if (n < size && text[n] == '.') for (n++; n < size && IsDigit(text[n]); n++) digits++;
    if (!digits) return 0;
    if (n < size && Lower(text[n]) == 'e') {
        int e = n + 1;
        if (e < size && (text[e] == '-' || text[e] == '+')) e++;
        if (e < size && IsDigit(text[e])) {
            while (e < size && IsDigit(text[e])) e++;
            n = e;
        }
    }
    for (int i = 0; i < n; i++) to[i] = text[i];
    to[n] = 0;
    return n;
}
}

extern "C" {
double Game__Atof(const char* text)
{
    // 10 to the power of 1, 2, 4, 8 ...: the last three are infinite in single precision
    constexpr float kInf = std::numeric_limits<float>::infinity();
    static const float kPowers[9] = {10.0f, 100.0f, 1.0e4f, 1.0e8f, 1.0e16f, 1.0e32f, kInf, kInf, kInf};

    while (IsSpace(*text)) text++;
    const bool negative = *text == '-';
    if (*text == '-' || *text == '+') text++;

    // The first 18 digits count; the exponent takes the place of the others and of the point.
    long long digits = 0;
    int taken = 0, before = 0, all = 0;
    bool point = false;
    for (;; text++) {
        if (*text == '.' && !point) { point = true; continue; }
        if (!IsDigit(*text)) break;
        all++;
        if (!point) before++;
        if (taken < 18) { digits = digits * 10 + (*text - '0'); taken++; }
    }
    if (!all) return negative ? -0.0 : 0.0;
    float value = (float)(double)digits;

    int exponent = 0;
    if (*text == 'e' || *text == 'E') {
        text++;
        const bool below = *text == '-';
        if (*text == '-' || *text == '+') text++;
        if (!IsDigit(*text)) return negative ? -value : value;          // the console forgets the point here: "1.5e" is 15
        U32 number = 0;                                                 // wraps around like the console's
        for (; IsDigit(*text); text++) number = number * 10 + (*text - '0');
        exponent = (S32)(below ? 0 - number : number);
    }
    exponent = (S32)((U32)exponent + before - taken);
    const bool divide = exponent < 0;
    U32 steps = divide ? 0 - (U32)exponent : exponent;
    if (steps > 511) steps = 511;
    float power = 1.0f;
    for (int i = 0; steps; steps >>= 1, i++) if (steps & 1) power *= kPowers[i];
    if (divide) value /= power;
    else value *= power;
    return negative ? -value : value;
}

int Game__Atoi(const char* text) { return ReadInteger(text, 10, true); }

int Game__Vsprintf(char* to, const char* format, va_list args) { return Print(to, kAnySize, format, args); }

// The console has none with a size; units use it where the port's texts can be longer.
int Game__Vsnprintf(char* to, size_t size, const char* format, va_list args) { return Print(to, size, format, args); }

int Game__Sprintf(char* to, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    const int count = Print(to, kAnySize, format, args);
    va_end(args);
    return count;
}

int Game__Snprintf(char* to, size_t size, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    const int count = Print(to, size, format, args);
    va_end(args);
    return count;
}

// Knows %d %u %x %f %e %g %s and %c, with a width, * and h or l; the game uses %d, %u and %f.
int Game__Sscanf(const char* text, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    const char* const start = text;
    int assigned = 0;
    bool noInput = false;                                               // the text ended before a value: -1 if there was none at all
    while (*format) {
        if (IsSpace(*format)) {
            while (IsSpace(*text)) text++;
            format++;
            if (!*text) break;
            continue;
        }
        if (*format != '%' || format[1] == '%') {
            if (*format == '%') format++;
            if (!*text) noInput = true;
            if (*text != *format) break;
            text++;
            format++;
            continue;
        }
        format++;
        bool skip = false, isShort = false, isLong = false;
        int width = 0;
        for (;; format++) {
            if (*format == '*') skip = true;
            else if (*format == 'h') isShort = true;
            else if (*format == 'l') isLong = true;
            else if (IsDigit(*format)) width = width * 10 + *format - '0';
            else break;
        }
        const char kind = *format++;
        if (kind != 'c') while (IsSpace(*text)) text++;
        if (!*text) { noInput = true; break; }

        char number[350];
        const int size = width && width < 349 ? width : 349;
        if (kind == 'd' || kind == 'u' || kind == 'x') {
            const unsigned base = kind == 'x' ? 16 : 10;
            const int length = TakeInteger(text, size, base, number);
            if (!length) break;
            text += length;
            if (skip) continue;
            const S32 value = ReadInteger(number, base, kind == 'd');
            if (isShort) *va_arg(args, S16*) = (S16)value;
            else *va_arg(args, S32*) = value;
        } else if (kind == 'f' || kind == 'e' || kind == 'g') {
            const int length = TakeFloat(text, size, number);
            if (!length) break;
            text += length;
            if (skip) continue;
            if (isLong) *va_arg(args, double*) = Game__Atof(number);
            else *va_arg(args, float*) = (float)Game__Atof(number);
        } else if (kind == 's' || kind == 'c') {
            char* to = skip ? nullptr : va_arg(args, char*);
            int left = width ? width : kind == 'c' ? 1 : 0x7FFFFFFF;
            for (; left && *text && (kind == 'c' || !IsSpace(*text)); left--, text++) if (to) *to++ = *text;
            if (to && kind == 's') *to = 0;
            if (skip) continue;
        } else {
            fprintf(stderr, "sscanf: \"%%%c\" is not supported (src/libc/console_text.cpp). The rest of \"%.40s\" was not read.\n", kind, start);
            break;
        }
        assigned++;
    }
    va_end(args);
    return noInput && !assigned ? -1 : assigned;
}

int Game__Strcasecmp(const char* a, const char* b)
{
    for (; *a && Lower(*a) == Lower(*b); a++, b++) {}
    return Lower((unsigned char)*a) - Lower((unsigned char)*b);
}

int Game__Strncasecmp(const char* a, const char* b, size_t count)
{
    if (!count) return 0;
    for (; --count && *a && Lower(*a) == Lower(*b); a++, b++) {}
    return Lower((unsigned char)*a) - Lower((unsigned char)*b);
}

void Game__Strlwr(char* text)
{
    for (; *text; text++) *text = (char)Lower(*text);
}
}
