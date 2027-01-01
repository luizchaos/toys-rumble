#ifndef TRK_H
#define TRK_H

#include "types.h"

// MetroTRK, the debugger of CodeWarrior that runs inside the console. It talks with the computer by packets: the
// computer asks to read and write memory and registers, to step and to continue, and the console tells when the program
// stops. The program can also read and write files of the computer. The game has it, but only the development hardware
// uses it.

#ifdef __cplusplus
extern "C" {
#endif

typedef enum TRKError {
    TRK_OK,
    TRK_ERROR_STEP,
    TRK_ERROR_ARGUMENT,
    TRK_ERROR_QUEUE_FULL = 0x100,
    TRK_ERROR_NO_BUFFER = 0x300,
    TRK_ERROR_BUFFER_FULL = 0x301,
    TRK_ERROR_BUFFER_END = 0x302,
    TRK_ERROR_UNKNOWN_COMMAND = 0x500,
    TRK_ERROR_MEMORY = 0x700,
    TRK_ERROR_REGISTER = 0x701,
    TRK_ERROR_EXCEPTION = 0x702,
    TRK_ERROR_UNSUPPORTED = 0x703,
    TRK_ERROR_PROCESS = 0x704,
    TRK_ERROR_THREAD = 0x705,
    TRK_ERROR_OS = 0x706,
    TRK_ERROR_REQUEST = 0x800,
} TRKError;

typedef enum TRKCommand {
    TRK_COMMAND_PING = 0x00,
    TRK_COMMAND_CONNECT = 0x01,
    TRK_COMMAND_DISCONNECT = 0x02,
    TRK_COMMAND_RESET = 0x03,
    TRK_COMMAND_COPY_VECTORS = 0x07,
    TRK_COMMAND_READ_MEMORY = 0x10,
    TRK_COMMAND_WRITE_MEMORY = 0x11,
    TRK_COMMAND_READ_REGISTERS = 0x12,
    TRK_COMMAND_WRITE_REGISTERS = 0x13,
    TRK_COMMAND_SET_OPTION = 0x17,
    TRK_COMMAND_CONTINUE = 0x18,
    TRK_COMMAND_STEP = 0x19,
    TRK_COMMAND_STOP = 0x1A,
    TRK_COMMAND_REPLY = 0x80,
    TRK_COMMAND_STOPPED = 0x90,
    TRK_COMMAND_EXCEPTION = 0x91,
    TRK_COMMAND_WRITE_FILE = 0xD0,
    TRK_COMMAND_READ_FILE = 0xD1,
    TRK_COMMAND_OPEN_FILE = 0xD2,
    TRK_COMMAND_CLOSE_FILE = 0xD3,
    TRK_COMMAND_SEEK_FILE = 0xD4,
} TRKCommand;

// The errors, as the computer receives them
typedef enum TRKReply {
    TRK_REPLY_OK = 0x00,
    TRK_REPLY_SIZE = 0x02,
    TRK_REPLY_ERROR = 0x03,
    TRK_REPLY_ARGUMENT = 0x11,
    TRK_REPLY_UNSUPPORTED = 0x12,
    TRK_REPLY_MEMORY = 0x13,
    TRK_REPLY_REGISTER = 0x14,
    TRK_REPLY_EXCEPTION = 0x15,
    TRK_REPLY_NOT_STOPPED = 0x16,
    TRK_REPLY_OS = 0x20,
    TRK_REPLY_PROCESS = 0x21,
    TRK_REPLY_THREAD = 0x22,
} TRKReply;

typedef enum TRKFileResult {
    TRK_FILE_OK,
    TRK_FILE_ERROR,
    TRK_FILE_END,
} TRKFileResult;

// The start of each packet. The fields after the command depend on it.
typedef union TRKWord {
    u8 byte;
    u32 word;
} TRKWord;

typedef struct TRKPacket {
    u32 size;
    TRKWord command;
    TRKWord argument; // The result of a reply
    union {
        u32 word;
        u16 halfword;
    } argument2;
    u8 rest[48];
} TRKPacket;

// How many bytes a packet can have after the start
#define TRK_MAX_DATA 0x800

#define TRK_BUFFER_COUNT 3
#define TRK_BUFFER_SIZE 0x880

typedef struct TRKBuffer {
    BOOL isUsed;
    u32 size;
    u32 position;
    u8 data[TRK_BUFFER_SIZE];
} TRKBuffer;

// A field of the packet in a buffer
#define TRK_FIELD(type, buffer, offset) (*(type*)((buffer)->data + (offset)))

typedef enum TRKEventType {
    TRK_EVENT_NONE,
    TRK_EVENT_QUIT,
    TRK_EVENT_PACKET,
    TRK_EVENT_BREAKPOINT,
    TRK_EVENT_EXCEPTION,
    TRK_EVENT_FILE,
} TRKEventType;

typedef struct TRKEvent {
    TRKEventType type;
    u32 id;
    int bufferIndex;
} TRKEvent;

typedef struct TRKBaseRegisters {
    u32 gpr[32];
    u32 pc;
    u32 lr;
    u32 cr;
    u32 ctr;
    u32 xer;
} TRKBaseRegisters;

// The registers of the program that is being debugged
typedef struct TRKCpu {
    u32 gpr[32];
    u32 pc;
    u32 lr;
    u32 cr;
    u32 ctr;
    u32 xer;
    u64 fpr[32];
    u64 fpscr;
    u64 fpecr;
    u32 sr[16];
    u32 tbl;
    u32 tbu;
    u32 hid0;
    u32 hid1;
    u32 msr;
    u32 pvr;
    u32 ibat[8]; // Upper and lower of each one
    u32 dbat[8];
    u32 tlb[7]; // DMISS, DCMP, HASH1, HASH2, IMISS, ICMP and RPA
    u32 sdr1;
    u32 dar;
    u32 dsisr;
    u32 sprg[4];
    u32 dec;
    u32 iabr;
    u32 ear;
    u32 dabr;
    u32 pmc[4];
    u32 sia;
    u32 mmcr0;
    u32 mmcr1;
    u32 thrm[3];
    u32 ictc;
    u32 l2cr;
    u32 userMonitor[13];
    u32 msscr0;
    u32 msscr1;
    u32 pir;
    u32 exceptionId;
    u32 gqr[8];
    u32 hid2;
    u32 wpar;
    u32 dmaU;
    u32 dmaL;
    u32 ps[32][2];
    u32 savedLr;
} TRKCpu;

// The registers of MetroTRK while the program runs
typedef struct TRKState {
    u32 gpr[32];
    u32 lr;
    u32 ctr;
    u32 xer;
    u32 msr;
    u32 dar;
    u32 dsisr;
    BOOL isStopped;
    BOOL hasInput;
    u8* input; // Not 0 when the computer sent something
} TRKState;

extern TRKCpu gTRKCPUState;
extern TRKState gTRKState;
extern u8 gTRKRestoreFlags[9]; // The time base and the decrementer
extern BOOL gTRKBigEndian;
extern u8* gTRKInputPendingPtr;

// Start
void InitMetroTRK(void);
void InitMetroTRK_BBA(void);
void EnableMetroTRKInterrupts(void);
int InitMetroTRKCommTable(int hardware);
int TRK_main(void);
int TRKInitializeNub(void);
int TRKTerminateNub(void);
void TRKNubWelcome(void);
BOOL TRKInitializeEndian(void);
void TRKNubMainLoop(void);
int TRKInitializeTarget(void);
void InitializeProgramEndTrap(void);
void TRKCopyVectors(void);
void TRKResetSystem(void);

// Communication
int TRKInitializeIntDrivenUART(BOOL isInterruptDriven, BOOL hasReceiveInterrupts, u8** input);
void TRKUARTInterruptHandler(void);
void TRKEnableExiInterrupts(void);
int TRKPoll(void);
int TRKRead(void* data, u32 size);
int TRKWrite(const void* data, u32 size);
void ReserveEXI2Port(void);
void UnreserveEXI2Port(void);
void TRK_board_display(const char* text);

int TRKInitializeSerialHandler(void);
int TRKTerminateSerialHandler(void);
int TRKReceivePacket(void); // Gives the index of the buffer, or -1
void TRKGetInput(void);
void TRKPostPacket(int bufferIndex);
int TRKSend(TRKBuffer* buffer);

// Buffers. The numbers in them are big endian.
int TRKInitializeMessageBuffers(void);
int TRKGetFreeBuffer(int* index, TRKBuffer** buffer);
void* TRKGetBuffer(int index);
void TRKReleaseBuffer(int index);
void TRKResetBuffer(TRKBuffer* buffer, BOOL keepsData);
int TRKSetPosition(TRKBuffer* buffer, u32 position);
int TRKAppend(TRKBuffer* buffer, const void* data, u32 size);
int TRKAppend8(TRKBuffer* buffer, u8 value);
int TRKAppend32(TRKBuffer* buffer, u32 value);
int TRKAppend64(TRKBuffer* buffer, u64 value);
int TRKAppendArray8(TRKBuffer* buffer, const u8* values, int count);
int TRKAppendArray32(TRKBuffer* buffer, const u32* values, int count);
int TRKTake(TRKBuffer* buffer, void* data, u32 size);
int TRKTake8(TRKBuffer* buffer, u8* value);
int TRKTake32(TRKBuffer* buffer, u32* value);
int TRKTake64(TRKBuffer* buffer, u64* value);
int TRKTakeArray8(TRKBuffer* buffer, u8* values, int count);
int TRKTakeArray32(TRKBuffer* buffer, u32* values, int count);

// Events
int TRKInitializeEventQueue(void);
BOOL TRKGetNextEvent(TRKEvent* event);
int TRKPostEvent(TRKEvent* event);
void TRKConstructEvent(TRKEvent* event, TRKEventType type);
void TRKDestructEvent(TRKEvent* event);

// Commands of the computer
BOOL TRKDispatchMessage(TRKBuffer* buffer);
BOOL TRKIsConnected(void);
int TRKOnConnect(TRKBuffer* buffer);
int TRKOnDisconnect(TRKBuffer* buffer);
int TRKOnReset(TRKBuffer* buffer);
int TRKOnCopyVectors(TRKBuffer* buffer);
int TRKOnReadMemory(TRKBuffer* buffer);
int TRKOnWriteMemory(TRKBuffer* buffer);
int TRKOnReadRegisters(TRKBuffer* buffer);
int TRKOnWriteRegisters(TRKBuffer* buffer);
int TRKOnContinue(TRKBuffer* buffer);
int TRKOnStep(TRKBuffer* buffer);
int TRKOnStop(TRKBuffer* buffer);
int TRKOnSetOption(TRKBuffer* buffer);

// Requests to the computer
int TRKNotifyStopped(TRKCommand command);
int TRKRequest(TRKBuffer* buffer, int* replyIndex);
int TRKTransferFile(u32 file, u8* data, u32* size, TRKFileResult* result, BOOL waitsReply, BOOL isRead);
int TRKRequestOpen(const char* path, u8 mode, u32* file, TRKFileResult* result);
int TRKRequestClose(int file, TRKFileResult* result);
int TRKRequestSeek(u32 file, u32* position, u8 origin, TRKFileResult* result);

// The program
u32 TRKGetMsr(void);
void TRKSetMsr(u32 msr);
void TRKInterruptHandler(void);
void TRKPostInterruptEvent(void);
void TRKSwapAndGo(void);
void TRKInterruptHandlerEnableInterrupts(void);
void TRKSaveExtended1Block(void);
void TRKRestoreExtended1Block(void);
int TRKTargetContinue(void);
BOOL TRKTargetStopped(void);
void TRKTargetSetStopped(unsigned int isStopped);
int TRKStop(void);
void TRKTargetSetInputPendingPtr(u8* input);
int TRKTargetInterrupt(TRKEvent* event);
int TRKTargetSupportRequest(void);
int TRKAppendStopInfo(TRKBuffer* buffer);
void TRKAppendExceptionInfo(TRKBuffer* buffer);
int TRKStep(u32 count, BOOL isOver);
int TRKStepOutOfRange(u32 start, u32 end, BOOL isOver);
u32 TRKGetPc(void);
u32 TRKTranslateAddress(u32 address);
u32 TRKGetCachedAddress(u32 address);

// `isSystem` is FALSE to use the address translation of the program
int TRKAccessMemory(void* data, u32 address, u32* size, BOOL isSystem, BOOL isRead);

// Each one is a block of registers of TRKCpu
int TRKAccessBase(u32 first, u32 last, TRKBuffer* buffer, u32* size, BOOL isRead);
int TRKAccessFloat(u32 first, u32 last, TRKBuffer* buffer, u32* size, BOOL isRead);
int TRKAccessSystem(u32 first, u32 last, TRKBuffer* buffer, u32* size, BOOL isRead);
int TRKAccessPaired(u32 first, u32 last, TRKBuffer* buffer, u32* size, BOOL isRead);

// Options
void TRKSetSerialIO(u8 isEnabled);
u8 TRKGetSerialIO(void);

// They are in the program, so they stop it with a trap, and MetroTRK does the work
u32 TRKTrapTransferFile(TRKCommand command, u32 file, u32* size, u8* data);

// The own versions of the functions of the C library, which can have breakpoints
void* TRKCopyMemory(void* dst, const void* src, u32 size);
void* TRKFillMemory(void* dst, int value, u32 size);
u32 TRKGetLength(const s8* text);
void TRKFlushCache(u32 address, int size);

#ifdef __cplusplus
}
#endif

#endif
