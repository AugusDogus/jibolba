// Texts: paths, tokens, names and numbers (src/game/files, src/game/engine, src/game/menus).
#include "case.h"

namespace {
char* Words(Case& t, const char* alphabet, int most, int room = 0, int least = 0)
{
    char text[128];
    int size = t.Int(least, most), letters = (int)strlen(alphabet);
    for (int i = 0; i < size; i++) text[i] = alphabet[t.Bits() % letters];
    text[size] = 0;
    return t.Text(text, room);
}
}

TEST(Paths)
{
    static const char kLetters[] = "abAB.\\/:d_1";
    char *path = Words(t, kLetters, 24, 100), *directory = Words(t, "ab\\/c", 12, 100, 1), *name = Words(t, kLetters, 12, 100);
    char* extension = t.Text(t.Chance(2) ? ".dbl" : "dbl");
    CALL(FileStream__NormalizeArchivePath, path, t.New<char>(100));
    CALL(Path__HasDirectorySeparator, path);
    CALL(Path__HasExtension, path);
    CALL(Path__BuildWithExtension, t.New<char>(100), directory, name, extension);
    CALL(Path__JoinWithExtension, t.New<char>(100), directory, name, extension);
    CALL(Path__ToForwardSlashes, path, t.New<char>(100));
    CALL(Path__ComparePrefix, name, path);
    CALL(Database__ComparePaths, path, directory);
    CALL(Path__StripExtension, path);
}
TEST(Tokens)
{
    char* text = Words(t, "ab ,\t=\"1", 30, 64);
    CALL(String__IsCharInSet, t.Int(0, 127), t.Text(" ,;="));
    char* token = t.New<char>(32);
    const char* at = text;
    for (int i = 0; i < 4 && *at; i++) {
        at = CALL(String__SkipWhitespace, at);
        at = CALL(String__ReadToken, at, t.Text(" ,="), token, t.Chance(4) ? 3 : 32, t.New<S32>());
    }
    CALL(String__TrimTrailingWhitespace, text);
}
TEST(EzStrings)
{
    char *a = Words(t, "aAbB12", 12, 64), *b = Words(t, "aAbB12", 12, 64), *out = t.New<char>(64);
    CALL(EzString__StrLen, a);
    CALL(EzString__StrCopy, out, a);
    CALL(EzString__StrNCopy, out, b, t.Int(1, 12));
    CALL(EzString__StrGreater, a, b);
}
TEST(NumbersInTexts)
{
    VarInteger* number = t.New<VarInteger>();
    t.Fill(number, 0, 1);
    char* text = Words(t, t.Chance(2) ? "0123456789" : "x0123456789abcdefABCDEF-+ ", 9, 32);
    CALL(VarInt__Parse, number, text);
    CALL(VarInt__ParseDigit, number, (char)t.Int(1, 127), t.Int(0, 1), t.New<S32>());
    CALL(VarInt__Format, number, t.Bits() >> t.Int(0, 31), t.New<char>(32), 32);
}
