#include "game/io/CPath.h"
#include "revolution/nand.h"
#include "revolution/os/OSError.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

CPath::CPath() : device_(DEVICE_NONE) {}

CPath::CPath(int device, const std::list<std::string>& names) : device_(device), names_(names) {}

CPath::~CPath() {}

namespace {

std::string GetNameOfDevice(int device) {
    if (CPath::DEVICE_FIRST_DRIVE <= device && device < CPath::DEVICE_FIRST_DRIVE + 26) {
        const char letter = device - CPath::DEVICE_FIRST_DRIVE + 'A';
        return std::string(&letter, 1);
    }
    if (device == CPath::DEVICE_NETWORK) {
        return std::string("\\");
    }
    if (device == CPath::DEVICE_DVD) {
        return std::string("dvd");
    }
    if (device == CPath::DEVICE_NAND) {
        return std::string("nand");
    }
    if (CPath::DEVICE_FIRST_NUMBER <= device && device < CPath::DEVICE_FIRST_DRIVE) {
        char number[5];
        snprintf(number, sizeof(number), "%d", device);
        return std::string(number);
    }
    return std::string("");
}

} // namespace

std::string CPath::ToString(bool withDevice) const {
    size_t length = 0;
    std::string device;

    char separator[2];
    char slash;
    if ((DEVICE_FIRST_DRIVE <= device_ && device_ < DEVICE_FIRST_DRIVE + 26) || device_ == DEVICE_NETWORK) {
        slash = '\\';
    } else {
        slash = '/';
    }
    separator[0] = slash;
    separator[1] = '\0';
    if (slash == '\\') {
        withDevice = true;
    }

    if (withDevice) {
        device.reserve(5);
        device = GetDeviceName();
        device += ":";
        length = device.size();
    }
    for (std::list<std::string>::const_iterator name = names_.begin(); name != names_.end(); ++name) {
        length += name->size() + 1;
    }

    std::string result;
    result.reserve(length);
    if (withDevice) {
        result += device;
    }
    for (std::list<std::string>::const_iterator name = names_.begin(); name != names_.end(); ++name) {
        result += separator;
        result += *name;
    }
    return result;
}

std::string CPath::GetDeviceName() const {
    return GetNameOfDevice(device_);
}

const char* CPath::SetDevice(const char* path) {
    if (strncmp(path, "nand:", 5) == 0) {
        device_ = DEVICE_NAND;
        return path + 5;
    }
    if (strncmp(path, "dvd:", 4) == 0) {
        device_ = DEVICE_DVD;
        return path + 4;
    }

    if ('0' <= path[0] && path[0] <= '9') {
        if (path[1] == ':') {
            device_ = atoi(path);
            return path + 2;
        }
        if ('0' <= path[1] && path[1] <= '9') {
            if (path[2] == ':') {
                device_ = atoi(path);
                return path + 3;
            }
            if ('0' <= path[2] && path[2] <= '9' && path[3] == ':') {
                device_ = atoi(path);
                if (device_ <= DEVICE_FIRST_DRIVE - 1) {
                    return path + 4;
                }
            }
        }
    }

    if ('A' <= path[0] && path[0] <= 'Z' && path[1] == ':') {
        device_ = DEVICE_FIRST_DRIVE + path[0] - 'A';
        return path + 2;
    }
    if ('a' <= path[0] && path[0] <= 'z' && path[1] == ':') {
        device_ = DEVICE_FIRST_DRIVE + path[0] - 'a';
        return path + 2;
    }
    if ((path[0] == '/' || path[0] == '\\') && (path[1] == '/' || path[1] == '\\')) {
        device_ = DEVICE_NETWORK;
        return path + 1;
    }

    device_ = DEVICE_DVD;
    return path;
}

void CPath::Set(const char* path) {
    SetNames(SetDevice(path), path);
}

void CPath::SetNames(const char* path, const char*) {
    const char* names = path;
    names_.clear();

    if (*names == '/' || *names == '\\') {
        ++names;
    } else if (device_ == DEVICE_DVD) {
        OSPanic("CPath.cpp", 155, "NANDAPP cannot access DVD.\n");
    } else if (device_ == DEVICE_NAND) {
        char folder[64];
        if (NANDGetCurrentDir(folder) != 0) {
            OSPanic("CPath.cpp", 168, "NANDGetCurrentDir failed\n");
        }
        AddNames(folder);
    } else {
        OSPanic("CPath.cpp", 175, "CNT, MCS cannot use relative directory.\n");
    }
    AddNames(names);
}

void CPath::AddNames(const char* path) {
    const char* end = path + strlen(path);
    while (path < end) {
        const char* slash = path;
        while (*slash != '\0') {
            if (*slash == '/' || *slash == '\\') {
                break;
            }
            ++slash;
        }
        if (*slash == '\0') {
            names_.push_back(std::string(path));
            return;
        }

        std::string name(path, slash);
        path = slash + 1;
        while (*path == '/' || *path == '\\') {
            ++path;
        }

        if (name != ".") {
            if (name == "..") {
                if (!names_.empty()) {
                    names_.pop_back();
                }
            } else if (name.size() != 0) {
                names_.push_back(name);
            }
        }
    }
}
