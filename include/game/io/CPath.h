#ifndef GAME_IO_CPATH_H
#define GAME_IO_CPATH_H

#include <list>
#include <string>

// The path of a file, with its device. Examples: "dvd:/a/b", "nand:/a", "5:/a", and in a development kit "C:\\a" and
// "\\\\server\\a".
class CPath {
public:
    enum Drive {
        DEVICE_DVD = 0,
        DEVICE_NAND = 1,
        DEVICE_FIRST_NUMBER = 2,
        DEVICE_FIRST_DRIVE = 512, // A drive of the computer, from A to Z
        DEVICE_NETWORK = 539,
        DEVICE_NONE = 540,
    };

    CPath();
    CPath(int device, const std::list<std::string>& names);
    ~CPath();

    // The device is always in the paths of a computer
    std::string ToString(bool withDevice) const;
    std::string ToString() const { return ToString(true); }
    std::string GetDeviceName() const;
    int GetDevice() const { return device_; }
    Drive GetDrive() const { return static_cast<Drive>(device_); }
    const std::list<std::string>& GetNames() const { return names_; }
    void SetNames(const std::list<std::string>& names); // In CFileData.cpp, the only file that uses it

    // Paths without a device are in the disc
    void Set(const char* path);
    // The path has no device
    void AddNames(const char* path);

    // Returns the text after the device
    const char* SetDevice(const char* path);

private:
    // The same, for the text after the device
    void SetNames(const char* path, const char* wholePath);

    int device_;
    std::list<std::string> names_; // Of the folders, and of the file at the end
};

#endif
