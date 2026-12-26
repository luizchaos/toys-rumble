#ifndef GAME_TEXT_CMSGRES_H
#define GAME_TEXT_CMSGRES_H

#include "types.h"

#include "stddef.h"

// A file with the messages of the game in one language (.bmg)
class CMsgRes {
public:
    // The text in the file has escape sequences like \\n. `convertEscapes` replaces them in the memory of the file.
    CMsgRes(void* file, bool convertEscapes);
    ~CMsgRes();

    int GetGroupId() const; // -1 without a file
    const wchar_t* GetMessage(int index) const;

private:
    enum Encoding {
        ENCODING_CP1252 = 1,
        ENCODING_UTF16,
        ENCODING_SJIS,
    };

    struct Header {
        char signature[8];
        u32 fileSize;
        u32 blockCount;
        u8 encoding;
        u8 padding[15];
    };

    struct Block {
        char type[4];
        u32 size; // With this header
    };

    struct InfoBlock : Block {
        u16 messageCount;
        u16 entrySize;
        u16 groupId;
        u8 defaultColor;
        u8 reserved;
        struct {
            u32 offset; // Inside the text block
            u32 attributes;
        } messages[1];
    };

    void ConvertEscapes();
    void ConvertWideEscapes();
    void FindBlocks();

    Header* header_;
    InfoBlock* info_;
    void* file_;
    Block* text_;
    Block* strings_;
};

// Compares two texts in the order of a dictionary. The result is like the one of strcmp.
int CompareText(const wchar_t* a, const wchar_t* b);

enum LetterCase {
    LETTER_CASE_LOWER = 1,
    LETTER_CASE_UPPER,
};

// Knows the Latin, Greek and Cyrillic letters
wchar_t ConvertCase(wchar_t c, int letterCase);

#define TEXT_LOCALE_EUROPE 0
#define TEXT_LOCALE_JAPAN 1

// With TEXT_LOCALE_EUROPE, toupper knows the same letters as ConvertCase
void SetTextLocale(int locale);

#endif
