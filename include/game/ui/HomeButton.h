#ifndef GAME_UI_HOMEBUTTON_H
#define GAME_UI_HOMEBUTTON_H

#include "revolution/hbm.h"
#include "types.h"
#include <functional>
#include <string>

// The files and the options of the menu of the HOME button
class CHBMParam {
public:
    enum Flags {
        // Leaving with these buttons loses data that was not saved, so the menu asks first
        FLAG_NOSAVE_MENU = 1 << 0,
        FLAG_NOSAVE_RESET = 1 << 1,
        FLAG_NOSAVE_ALL = 1 << 2,
        FLAG_IGNORE_CLASSIC = 1 << 3, // The Classic Controller does not open or control the menu
        FLAG_KEEP_FILES = 1 << 4,     // Loads the files once, instead of each time that the menu opens
    };

    CHBMParam();
    ~CHBMParam();

    void SetFolder(const char* path) { folder_ = path; }
    void SetSoundFolder(const char* path) { soundFolder_ = path; }
    void SetManualFolder(const char* path) { manualFolder_ = path; }
    void SetNoSaveMessagePath(const char* path) { noSaveMessagePath_ = path; }
    void SetMessagePath(const char* path) { messagePath_ = path; }
    void SetManualMessagePath(const char* path) { manualMessagePath_ = path; }
    void SetManualImagePath(const char* path) { manualImagePath_ = path; }
    void SetManualImageName(const char* name) { manualImageName_ = name; }
    void SetFlags(u32 flags) { flags_ |= flags; }
    void SetOpenCallback(const std::tr1::function<void()>& callback);
    void SetCloseCallback(const std::tr1::function<bool(HBMSelectBtnNum)>& callback);

    const std::string& GetFolder() const { return folder_; }
    const std::string& GetSoundFolder() const { return soundFolder_; }
    const std::string& GetManualFolder() const { return manualFolder_; }
    const char* GetNoSaveMessagePath() const { return noSaveMessagePath_.c_str(); }
    const char* GetMessagePath() const { return messagePath_.c_str(); }
    const char* GetManualMessagePath() const { return manualMessagePath_.c_str(); }
    const char* GetManualImagePath() const { return manualImagePath_.c_str(); }
    const char* GetManualImageName() const { return manualImageName_.c_str(); }
    float GetFrameRate() const { return frameRate_; }
    bool HasFlags(u32 flags) const { return (flags_ & flags) != 0; }
    const std::tr1::function<void()>& GetOpenCallback() const { return openCallback_; }
    const std::tr1::function<bool(HBMSelectBtnNum)>& GetCloseCallback() const { return closeCallback_; }

private:
    u32 flags_;
    float frameRate_;
    std::string folder_;
    std::string soundFolder_;
    std::string manualFolder_;
    std::string noSaveMessagePath_;
    std::string messagePath_;
    std::string manualMessagePath_;
    std::string manualImagePath_; // A file of g3d
    std::string manualImageName_; // The texture in that file
    std::tr1::function<void()> openCallback_;
    // Returns true if it already did what the player chose
    std::tr1::function<bool(HBMSelectBtnNum)> closeCallback_;
};

inline void CHBMParam::SetOpenCallback(const std::tr1::function<void()>& callback) {
    openCallback_ = callback;
}

inline void CHBMParam::SetCloseCallback(const std::tr1::function<bool(HBMSelectBtnNum)>& callback) {
    closeCallback_ = callback;
}

inline CHBMParam::Flags operator|(CHBMParam::Flags a, CHBMParam::Flags b) {
    return static_cast<CHBMParam::Flags>(static_cast<u32>(a) | static_cast<u32>(b));
}

namespace HomeButton {

// With `background`, the other fibers run while the files load
bool Init(const CHBMParam& param, bool background);
void Finish();
void Update();
void Draw();
bool IsOpen();

// Coordinates with the origin in the center of the picture and the size that the library expects
void SetUpCoordinates();

} // namespace HomeButton

#endif
