#include "game/text/TextLayout.h"

#define IDEOGRAPHIC_SPACE 0x3000 // As wide as a Japanese character

namespace {

// What comes before the current character, in the same line
enum State {
    STATE_EMPTY,
    STATE_FIRST_WORD,
    STATE_WORD,
    STATE_SPACE,
};

} // namespace

std::wstring WrapText(const std::wstring& text, nw4r::ut::TextWriterBase<wchar_t>& writer, float width) {
    std::wstring result;
    result.reserve(text.size());

    size_t lineStart = 0;
    size_t spaceStart;
    size_t wordStart;
    State state = STATE_EMPTY;
    float lineWidth = 0.0f; // Without the last space and the last word
    float spaceWidth;
    float wordWidth;

    for (size_t i = 0; i < text.size(); i++) {
        wchar_t character = text[i];

        if (character == L'\n') {
            switch (state) {
                case STATE_FIRST_WORD:
                case STATE_WORD:
                    result += text.substr(lineStart, i - lineStart);
                    break;
                case STATE_SPACE:
                    result += text.substr(lineStart, spaceStart - lineStart);
                    break;
            }
            result.push_back(L'\n');
            lineWidth = 0.0f;
            lineStart = i + 1;
            state = STATE_EMPTY;
            continue;
        }

        const float characterWidth = writer.IsWidthFixed()
                                         ? writer.GetFixedWidth()
                                         : writer.GetFont()->GetCharWidth(character) * writer.GetScaleX();

        if (character == L' ' || character == IDEOGRAPHIC_SPACE) {
            switch (state) {
                case STATE_WORD:
                    lineWidth += spaceWidth;
                    // fallthrough
                case STATE_FIRST_WORD:
                    lineWidth += wordWidth;
                    // fallthrough
                case STATE_EMPTY:
                    spaceWidth = 0.0f;
                    spaceStart = i;
                    state = STATE_SPACE;
                    break;
            }
            spaceWidth += characterWidth;
            continue;
        }

        switch (state) {
            case STATE_EMPTY:
            startWord:
                wordWidth = characterWidth;
                wordStart = i;
                state = STATE_FIRST_WORD;
                break;

            case STATE_FIRST_WORD:
                if (width < wordWidth + characterWidth) {
                    // The word alone does not fit, so it breaks here
                    result += text.substr(lineStart, i - lineStart);
                    result.push_back(L'\n');
                    lineWidth = 0.0f;
                    lineStart = i;
                    goto startWord;
                }
                wordWidth += characterWidth;
                break;

            case STATE_WORD:
                wordWidth += characterWidth;
                if (width < wordWidth + (lineWidth + spaceWidth)) {
                    // The whole word goes to the next line
                    result += text.substr(lineStart, spaceStart - lineStart);
                    result.push_back(L'\n');
                    lineWidth = 0.0f;
                    lineStart = wordStart;
                    state = STATE_FIRST_WORD;
                }
                break;

            case STATE_SPACE:
                if (width < characterWidth + (lineWidth + spaceWidth)) {
                    result += text.substr(lineStart, spaceStart - lineStart);
                    result.push_back(L'\n');
                    lineWidth = 0.0f;
                    lineStart = i;
                    goto startWord;
                }
                wordWidth = characterWidth;
                wordStart = i;
                state = STATE_WORD;
                break;
        }
    }

    result += text.substr(lineStart);
    return result;
}

std::wstring WrapText(const std::wstring& text, const nw4r::lyt::TextBox& textBox) {
    nw4r::ut::TextWriterBase<wchar_t> writer;
    writer.SetFont(*textBox.GetFont());
    const nw4r::lyt::Size& fontSize = textBox.GetFontSize();
    writer.SetFontSize(fontSize.width, fontSize.height);
    writer.SetCharSpace(textBox.GetCharSpace());
    return WrapText(text, writer, textBox.GetSize().width);
}
