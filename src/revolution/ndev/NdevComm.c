#include "revolution/ndev.h"
#include "revolution/hw_regs.h"

#define OS_INTERRUPT_PI_DEBUG 25
#define OS_INTERRUPTMASK_PI_DEBUG (0x80000000U >> OS_INTERRUPT_PI_DEBUG)
#define OS_INTERRUPTMASK_EXI_2 0x18000

// The commands of the registers
#define STATUS 0x34000000
#define READ_MAIL 0x34000200
#define WRITE_MAIL 0xB4000100

#define STATUS_SENDING 4 // The computer did not read the last mail
#define STATUS_NO_MAIL 8

// The memory of the device has two pages for each direction, that take turns
#define MEMORY_START 0xD10000
#define MEMORY_RECEIVE 0x1000
#define PAGE_SIZE 0x800

// A mail says that there is data in the memory: its size, and a count that gives the page
#define MAIL_ID 0x1F000000
#define MAIL_SIZE 0x1FFF

#define ROUND_UP_4(x) (((x) + 3) & -4)

static u32 sReceivedSize;
static u32 sMail;
static u8 sHasInput;
static __OSInterruptHandler sInterruptCallback;
static __OSInterruptHandler sInputCallback;

static u8 ReadStatus(void);
static void WaitForSend(void);

static inline u32 MakeMail(u32 count, u32 size) {
    return (count & 0xFF) << 16 | MAIL_ID | size & MAIL_SIZE;
}

static inline u32 GetMailCount(u32 mail) {
    return (mail & 0xFF0000) >> 16;
}

static inline u32 GetMailPage(u32 mail) {
    if (!(GetMailCount(mail) & 1)) {
        return 0;
    }
    return PAGE_SIZE;
}

static inline BOOL IsMail(u32 mail) {
    return (mail & MAIL_ID) == MAIL_ID;
}

static inline u32 GetMailSize(u32 mail) {
    return mail & MAIL_SIZE;
}

static inline u32 GetMemoryCommand(u32 offset) {
    return ((offset + MEMORY_START) * 64) & 0x3FFFFF00;
}

static inline BOOL ReadMail(u32* mail) {
    return NdevExiReadRegister(READ_MAIL, mail, sizeof(*mail));
}

static inline BOOL WriteMail(u32 mail) {
    return NdevExiWriteRegister(WRITE_MAIL, &mail, sizeof(mail));
}

static inline BOOL ReadMemory(u32 offset, void* data, u32 size) {
    return NdevExiReadMemory(GetMemoryCommand(offset), data, size);
}

static inline BOOL WriteMemory(u32 offset, const void* data, u32 size) {
    return NdevExiWriteMemory(GetMemoryCommand(offset) | 0x80000000, data, size);
}

void OnNdevInput(__OSInterrupt type, OSContext* context) {
    sHasInput = TRUE;
    if (sInputCallback != NULL) {
        sInputCallback(0, context);
    }
}

void OnNdevInterrupt(__OSInterrupt type, OSContext* context) {
    PI_REGS[0] = 0x1000;
    if (sInterruptCallback != NULL) {
        sInterruptCallback(type, context);
    }
}

void NdevInit(u8** hasInput, __OSInterruptHandler callback) {
    BOOL enabled = OSDisableInterrupts();
    *hasInput = &sHasInput;
    sInputCallback = callback;
    NdevExiInit();
    OSRestoreInterrupts(enabled);
}

static u8 ReadStatus(void) {
    u8 status;
    NdevExiReadRegister(STATUS, &status, sizeof(status));
    return status;
}

static void CheckMail(void) {
    u8 status = ReadStatus();
    if (!(status & STATUS_NO_MAIL)) {
        u32 mail;
        ReadMail(&mail);
        if (IsMail(mail)) {
            sMail = mail;
            sReceivedSize = GetMailSize(mail);
            sHasInput = TRUE;
        }
    }
}

void NdevInitInterrupts(void) {
    __OSMaskInterrupts(OS_INTERRUPTMASK_EXI_2);
    __OSMaskInterrupts(OS_INTERRUPTMASK_PI_DEBUG);
    sInterruptCallback = OnNdevInput;
    __OSSetInterruptHandler(OS_INTERRUPT_PI_DEBUG, OnNdevInterrupt);
    __OSUnmaskInterrupts(OS_INTERRUPTMASK_PI_DEBUG);
}

u32 NdevQuery(void) {
    sHasInput = FALSE;
    if (sReceivedSize == 0) {
        BOOL enabled = OSDisableInterrupts();
        CheckMail();
        OSRestoreInterrupts(enabled);
    }
    return sReceivedSize;
}

BOOL NdevRead(void* data, u32 size) {
    BOOL enabled = OSDisableInterrupts();
    ReadMemory(GetMailPage(sMail) + MEMORY_RECEIVE, data, ROUND_UP_4(size));
    sReceivedSize = 0;
    sHasInput = FALSE;
    OSRestoreInterrupts(enabled);
    return FALSE;
}

BOOL NdevWrite(const void* data, u32 size) {
    static u8 sCount = 128;
    BOOL enabled = OSDisableInterrupts();
    u32 offset;
    u32 mail;
    WaitForSend();

    offset = 0;
    if (!(++sCount & 1)) {
        offset = 0;
    } else {
        offset = PAGE_SIZE;
    }
    while (WriteMemory(offset, data, ROUND_UP_4(size)) == FALSE) {
    }
    WaitForSend();

    mail = MakeMail(sCount, size);
    while (WriteMail(mail) == FALSE) {
    }
    WaitForSend();
    OSRestoreInterrupts(enabled);
    return FALSE;
}

static void WaitForSend(void) {
    while (ReadStatus() & STATUS_SENDING) {
    }
}

void NdevOpen(void) {}

void NdevClose(void) {}
