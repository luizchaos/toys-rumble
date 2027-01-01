#include "revolution/os/OSError.h"
#include "trk.h"

int TRKTransferFile(u32 file, u8* data, u32* size, TRKFileResult* result, BOOL waitsReply, BOOL isRead) {
    int error;
    int replyIndex;
    TRKBuffer* reply;
    u32 pieceSize;
    int index;
    TRKBuffer* buffer;
    u32 done;
    u8 pieceResult;
    u32 replySize;
    BOOL isEnd;
    TRKPacket packet;
    if (data == NULL || *size == 0) {
        return TRK_ERROR_ARGUMENT;
    }
    isEnd = FALSE;
    *result = TRK_FILE_OK;
    done = 0;
    error = TRK_OK;
    while (!isEnd && done < *size && error == TRK_OK && *result == 0) {
        TRKFillMemory(&packet, 0, sizeof(TRKPacket));
        if (*size - done <= TRK_MAX_DATA) {
            pieceSize = *size - done;
        } else {
            pieceSize = TRK_MAX_DATA;
        }
        packet.command.byte = isRead ? TRK_COMMAND_READ_FILE : TRK_COMMAND_WRITE_FILE;
        if (isRead) {
            packet.size = sizeof(TRKPacket);
        } else {
            packet.size = pieceSize + sizeof(TRKPacket);
        }
        packet.argument.word = file;
        packet.argument2.halfword = pieceSize;
        TRKGetFreeBuffer(&index, &buffer);
        error = TRKAppendArray8(buffer, (u8*)&packet, sizeof(TRKPacket));
        if (!isRead && error == TRK_OK) {
            error = TRKAppendArray8(buffer, data + done, pieceSize);
        }
        if (error == TRK_OK) {
            if (waitsReply) {
                error = TRKRequest(buffer, &replyIndex);
                if (error == TRK_OK) {
                    reply = (TRKBuffer*)TRKGetBuffer(replyIndex);
                }
                pieceResult = TRK_FIELD(u32, reply, 16);
                replySize = TRK_FIELD(u16, reply, 20);
                if (isRead && error == TRK_OK && replySize <= pieceSize) {
                    TRKSetPosition(reply, sizeof(TRKPacket));
                    error = TRKTakeArray8(reply, data + done, replySize);
                    if (error == TRK_ERROR_BUFFER_END) {
                        error = TRK_OK;
                    }
                }
                if (replySize != pieceSize) {
                    pieceSize = replySize;
                    isEnd = TRUE;
                }
                *result = (TRKFileResult)pieceResult;
                TRKReleaseBuffer(replyIndex);
            } else {
                error = TRKSend(buffer);
            }
        }
        TRKReleaseBuffer(index);
        done += pieceSize;
    }
    *size = done;
    return error;
}

// Sends a packet, and waits for its reply. The commands that come before it go to the queue.
int TRKRequest(TRKBuffer* buffer, int* replyIndex) {
    int error;
    TRKBuffer* reply;
    u8 command;
    int replyError;
    BOOL isBad;
    error = TRKSend(buffer);
    if (error == TRK_OK) {
        isBad = FALSE;
        while (TRUE) {
            do {
                *replyIndex = TRKReceivePacket();
            } while (*replyIndex == -1);
            reply = TRKGetBuffer(*replyIndex);
            TRKSetPosition(reply, 0);
            command = TRK_FIELD(u8, reply, 4);
            if (command >= TRK_COMMAND_REPLY) {
                break;
            }
            TRKPostPacket(*replyIndex);
            *replyIndex = -1;
        }
        if (*replyIndex != -1) {
            if (reply->size < sizeof(TRKPacket)) {
                OSReport("MetroTRK - bad reply size %ld\n", reply->size);
                isBad = TRUE;
            }
            if (error == TRK_OK && !isBad) {
                replyError = TRK_FIELD(u8, reply, 8);
            }
            if (error == TRK_OK && !isBad) {
                if ((int)command != TRK_COMMAND_REPLY || replyError != TRK_REPLY_OK) {
                    isBad = TRUE;
                }
            }
            if (error != TRK_OK || isBad) {
                TRKReleaseBuffer(*replyIndex);
                *replyIndex = -1;
            }
        }
    }
    if (*replyIndex == -1) {
        OSReport("MetroTRK - failed in RequestSend\n");
        error = TRK_ERROR_REQUEST;
    }
    return error;
}

int TRKRequestOpen(const char* path, u8 mode, u32* file, TRKFileResult* result) {
    int error;
    int replyIndex;
    int index;
    TRKBuffer* reply;
    TRKBuffer* buffer;
    TRKPacket packet;
    TRKFillMemory(&packet, 0, sizeof(TRKPacket));
    *file = 0;
    packet.command.byte = TRK_COMMAND_OPEN_FILE;
    packet.size = TRKGetLength((const s8*)path) + sizeof(TRKPacket) + 1;
    packet.argument.byte = mode;
    packet.argument2.halfword = TRKGetLength((const s8*)path) + 1;
    TRKGetFreeBuffer(&index, &buffer);
    error = TRKAppendArray8(buffer, (u8*)&packet, sizeof(TRKPacket));
    if (error == TRK_OK) {
        error = TRKAppendArray8(buffer, (u8*)path, TRKGetLength((const s8*)path) + 1);
    }
    if (error == TRK_OK) {
        *result = TRK_FILE_OK;
        error = TRKRequest(buffer, &replyIndex);
        if (error == TRK_OK) {
            reply = TRKGetBuffer(replyIndex);
        }
        *result = TRK_FIELD(u32, reply, 16);
        *file = TRK_FIELD(u32, reply, 8);
        TRKReleaseBuffer(replyIndex);
    }
    TRKReleaseBuffer(index);
    return error;
}

int TRKRequestClose(int file, TRKFileResult* result) {
    int error;
    int replyIndex;
    int index;
    TRKBuffer* buffer;
    TRKBuffer* reply;
    TRKPacket packet;
    TRKFillMemory(&packet, 0, sizeof(TRKPacket));
    packet.command.byte = TRK_COMMAND_CLOSE_FILE;
    packet.size = sizeof(TRKPacket);
    packet.argument.word = file;
    error = TRKGetFreeBuffer(&index, &buffer);
    if (error == TRK_OK) {
        error = TRKAppendArray8(buffer, (u8*)&packet, sizeof(TRKPacket));
    }
    if (error == TRK_OK) {
        *result = TRK_FILE_OK;
        error = TRKRequest(buffer, &replyIndex);
        if (error == TRK_OK) {
            reply = TRKGetBuffer(replyIndex);
        }
        if (error == TRK_OK) {
            *result = TRK_FIELD(u32, reply, 16);
        }
        TRKReleaseBuffer(replyIndex);
    }
    TRKReleaseBuffer(index);
    return error;
}

int TRKRequestSeek(u32 file, u32* position, u8 origin, TRKFileResult* result) {
    int error;
    int replyIndex;
    int index;
    TRKBuffer* buffer;
    TRKBuffer* reply;
    TRKPacket packet;
    TRKFillMemory(&packet, 0, sizeof(TRKPacket));
    packet.command.byte = TRK_COMMAND_SEEK_FILE;
    packet.size = sizeof(TRKPacket);
    packet.argument.word = file;
    packet.argument2.word = *position;
    packet.rest[0] = origin;
    error = TRKGetFreeBuffer(&index, &buffer);
    if (error == TRK_OK) {
        error = TRKAppendArray8(buffer, (u8*)&packet, sizeof(TRKPacket));
    }
    if (error == TRK_OK) {
        *result = TRK_FILE_OK;
        *position = -1;
        error = TRKRequest(buffer, &replyIndex);
        if (error == TRK_OK) {
            reply = TRKGetBuffer(replyIndex);
            if (reply != NULL) {
                *result = TRK_FIELD(u32, reply, 16);
                *position = TRK_FIELD(u32, reply, 24);
            }
        }
        TRKReleaseBuffer(replyIndex);
    }
    TRKReleaseBuffer(index);
    return error;
}
