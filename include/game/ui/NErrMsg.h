#ifndef GAME_UI_NERRMSG_H
#define GAME_UI_NERRMSG_H

#include "game/text/Font.h"
#include "types.h"
#include <functional>
#include <memory>

// The screen of the errors that the game cannot recover from
namespace NErrMsg {

// What the player can do in the screen
enum Exit {
    EXIT_NONE, // Not even with the RESET and POWER buttons
    EXIT_MENU,
    EXIT_DATA_MANAGER,
};

// When to call a function, as bits
#define ERRMSG_CALL_EACH_FRAME 0x1
#define ERRMSG_CALL_ON_SHOW 0x2

// Keeps the pointers to the archive and to the name of the layout. The buttons are the ones that leave the screen.
void Init(const void* archive, const char* layoutName, const char* fontName, u32 wiiButtons, u32 gameCubeButtons);

// The fonts of the layout. Without them, or after their owner deletes them, the text uses the font of the console.
void SetFonts(const std::tr1::shared_ptr<FontMap>& fonts);

// Never returns. `text` can be NULL, to keep the one of the layout.
void Show(const wchar_t* text, int exit);

// The screen calls the functions from the newest to the oldest. Returns an ID.
int AddCallback(const std::tr1::function<void()>& callback, int flags);

} // namespace NErrMsg

#endif
