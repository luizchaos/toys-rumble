#include "revolution/nand.h"

#include "revolution/nand/NANDInternal.h"
#include "revolution/os/OSError.h"

// A block has 16 KiB
#define MB_TO_BLOCKS(mb) ((mb) * 64)

#define MAX_HOME_BLOCKS MB_TO_BLOCKS(16)
#define MAX_HOME_INODES 32
#define MAX_USER_BLOCKS MB_TO_BLOCKS(272)
#define MAX_USER_INODES 4000

#define STATE_CHECK 20
#define STATE_AVAILABLE_AREA 21

static const char* USER_DIR_LIST[] = {
    "/meta",
    "/ticket",
    "/title/00010000",
    "/title/00010001",
    "/title/00010003",
    "/title/00010004",
    "/title/00010005",
    "/title/00010006",
    "/title/00010007",
    "/shared2/title",
    NULL,
};

static void nandUserAreaCallback(ISFSError result, void* arg);

static u32 SubtractClamped(u32 a, u32 b) {
    return a < b ? 0 : a - b;
}

static u32 CheckLimits(u32 blocks, u32 inodes, u32 homeBlocks, u32 homeInodes, u32 userBlocks, u32 userInodes) {
    u32 answer = 0;

    if (homeBlocks + blocks > MAX_HOME_BLOCKS) {
        answer |= NAND_CHECK_HOME_NO_SPACE;
    }
    // The home directory itself takes one more inode
    if (homeInodes + inodes > MAX_HOME_INODES + 1) {
        answer |= NAND_CHECK_HOME_NO_INODES;
    }
    if (userBlocks + blocks > MAX_USER_BLOCKS) {
        answer |= NAND_CHECK_USER_NO_SPACE;
    }
    if (userInodes + inodes > MAX_USER_INODES) {
        answer |= NAND_CHECK_USER_NO_INODES;
    }
    return answer;
}

s32 NANDCheckAsync(u32 blocks, u32 inodes, u32* answer, NANDCallback callback, NANDCommandBlock* block) {
    ISFSError error;

    if (!nandIsInitialized()) {
        return NAND_RESULT_FATAL_ERROR;
    }

    block->callback = callback;
    block->requiredBlocks = blocks;
    block->requiredInodes = inodes;
    block->answer = answer;
    block->userBlocks = 0;
    block->userInodes = 0;
    block->workBlocks = 0;
    block->workInodes = 0;
    block->dir = USER_DIR_LIST;
    block->state = STATE_CHECK;
    error = ISFS_GetUsageAsync((const u8*)nandGetHomeDir(), &block->homeBlocks, &block->homeInodes,
                               nandUserAreaCallback, block);
    return nandConvertErrorCode(error);
}

// Runs once per directory of USER_DIR_LIST, adding up what each one uses
static void nandUserAreaCallback(ISFSError result, void* arg) {
    NANDCommandBlock* block = (NANDCommandBlock*)arg;

    if (result == ISFS_ERROR_OK || result == ISFS_ERROR_NOEXISTS) {
        const char* dir = *block->dir;

        if (result == ISFS_ERROR_OK) {
            block->userBlocks += block->workBlocks;
            block->userInodes += block->workInodes;
        }

        if (dir) {
            ISFSError error;

            block->dir++;
            error = ISFS_GetUsageAsync((const u8*)dir, &block->workBlocks, &block->workInodes, nandUserAreaCallback,
                                       arg);
            if (error != ISFS_ERROR_OK) {
                block->callback(nandConvertErrorCode(error), block);
            }
        } else if (block->state == STATE_CHECK) {
            *block->answer = CheckLimits(block->requiredBlocks, block->requiredInodes, block->homeBlocks,
                                         block->homeInodes, block->userBlocks, block->userInodes);
            block->callback(nandConvertErrorCode(ISFS_ERROR_OK), block);
        } else if (block->state == STATE_AVAILABLE_AREA) {
            u32 userBlocks = SubtractClamped(MAX_USER_BLOCKS, block->userBlocks);
            u32 userInodes = SubtractClamped(MAX_USER_INODES, block->userInodes);
            u32 homeBlocks = SubtractClamped(MAX_HOME_BLOCKS, block->homeBlocks);
            u32 homeInodes = SubtractClamped(MAX_HOME_INODES + 1, block->homeInodes);

            *(u32*)block->bytes = userBlocks < homeBlocks ? userBlocks : homeBlocks;
            *(u32*)block->inodes = userInodes < homeInodes ? userInodes : homeInodes;
            block->callback(nandConvertErrorCode(ISFS_ERROR_OK), block);
        } else {
            OSReport("Illegal status is detected at %s()", __FUNCTION__);
            block->callback(nandConvertErrorCode(ISFS_ERROR_UNKNOWN), block);
        }
    } else {
        block->callback(nandConvertErrorCode(result), block);
    }
}
