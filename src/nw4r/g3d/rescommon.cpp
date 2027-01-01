#include "nw4r/g3d_res.h"

#include <string.h>

namespace nw4r {
namespace g3d {

bool ResName::operator==(const ResName other) const {
    if (GetLength() == other.GetLength()) {
        return strcmp(GetName(), other.GetName()) == 0;
    }
    return false;
}

namespace detail {

void ResWriteBPCmd(u8* command, u32 value) {
    ResWrite_u8(command + 0, COMMAND_LOAD_BP);
    ResWrite_u32(command + 1, value);
}

void ResWriteBPCmd(u8* command, u32 value, u32 mask) {
    ResWrite_u8(command + 0, COMMAND_LOAD_BP);
    u32 current;
    ResReadBPCmd(command + 0, &current);
    current &= ~mask;
    value &= mask;
    ResWrite_u32(command + 1, value | current);
}

void ResWriteCPCmd(u8* command, u8 address, u32 value) {
    ResWrite_u8(command + 0, COMMAND_LOAD_CP);
    ResWrite_u8(command + 1, address);
    ResWrite_u32(command + 2, value);
}

void ResWriteXFCmd(u8* command, u16 address, u32 value) {
    ResWrite_u8(command + 0, COMMAND_LOAD_XF);
    ResWrite_u16(command + 1, 0); // One value
    ResWrite_u16(command + 3, address);
    ResWrite_u32(command + 5, value);
}

// The mask says which bits the next command changes
void ResWriteSSMask(u8* command, u32 mask) {
    u32 value = ResRead_u32(command + 1);
    value |= mask;
    value |= BP_MASK << 24;
    ResWriteBPCmd(command + 0, value);
}

} // namespace detail

} // namespace g3d
} // namespace nw4r
