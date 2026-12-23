/*
 * The state machine of the drive. One command runs at a time: each state
 * starts a low-level command, whose callback picks the next state. Errors that
 * need the user, such as a wrong disc, wait for the cover to open and close.
 */
#include "revolution/dvd.h"
#include "revolution/es.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSBootInfo.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSInterrupt.h"
#include "string.h"

#define DVD_COMMAND_READ 1
#define DVD_COMMAND_SEEK 2
#define DVD_COMMAND_CHANGE_DISK 3
#define DVD_COMMAND_BSREAD 4
#define DVD_COMMAND_READID 5
#define DVD_COMMAND_REQUEST_AUDIO_ERROR 9
#define DVD_COMMAND_REQUEST_PLAY_ADDR 10
#define DVD_COMMAND_REQUEST_START_ADDR 11
#define DVD_COMMAND_REQUEST_LENGTH 12
#define DVD_COMMAND_AUDIO_BUFFER_CONFIG 13
#define DVD_COMMAND_INQUIRY 14
#define DVD_COMMAND_BS_CHANGE_DISK 15
#define DVD_COMMAND_STOP_MOTOR 16
#define DVD_COMMAND_RESET 32
#define DVD_COMMAND_UNENCRYPTED_READ 33
#define DVD_COMMAND_OPEN_PARTITION 34
#define DVD_COMMAND_CLOSE_PARTITION 35
#define DVD_COMMAND_CHECK_DISK 36
#define DVD_COMMAND_SET_MAXIMUM_ROTATION 37
#define DVD_COMMAND_GET_COVER_STATUS 38
#define DVD_COMMAND_REQUEST_ERROR 39
#define DVD_COMMAND_CHECK_DISK_ID 40
#define DVD_COMMAND_GET_PARTITION_PARAMS 41
#define DVD_COMMAND_OPEN_PARTITION_WITH_PARAMS 42

// The top byte of an error is the state of the drive, the rest is the reason
#define ERROR_STATE_MASK 0xFF000000
#define ERROR_REASON_MASK 0x00FFFFFF
#define ERROR_STATE_READY 0x00000000
#define ERROR_STATE_COVER_OPEN 0x01000000
#define ERROR_STATE_DISK_CHANGE 0x02000000
#define ERROR_STATE_NO_DISK 0x03000000

#define ERROR_MOTOR_STOPPED 0x020400
#define ERROR_NOT_READY 0x023A00
#define ERROR_UNRECOVERED_READ 0x031100
#define ERROR_INVALID_COMMAND 0x052000
#define ERROR_INVALID_FIELD 0x053000
#define ERROR_MEDIUM_CHANGED 0x062800
#define ERROR_MEDIUM_REMOVED 0x0B5A01

// Errors of this library
#define ERROR_UNEXPECTED 0x01234567
#define ERROR_TIMEOUT 0x01234568
#define ERROR_SECURITY 0x01234569

// Results of CategorizeError
#define ERROR_NEEDS_USER 0
#define ERROR_FATAL 1
#define ERROR_STOP_AND_RETRY 2
#define ERROR_RETRY 3

// Where to go on after a command was canceled
#define RESUME_NONE 0
#define RESUME_WRONG_DISK 1
#define RESUME_RETRY 2
#define RESUME_NO_DISK 3
#define RESUME_COVER_OPEN 4
#define RESUME_ERROR 5
#define RESUME_COVER_CLOSED 6
#define RESUME_MOTOR_STOPPED 7

#define MOTOR_RUNNING 0
#define MOTOR_NEEDS_RESET 1
#define MOTOR_STOPPED 2

#define BOOT_MAGIC_BOOTROM 0x0D15EA5E
#define BOOT_MAGIC_JTAG 0xE5207C22

#define OS_LOCKED 0x80
#define DEVICE_CODE_NEEDS_SLOW_ROTATION (u16)(0x8000 | 3)

#define DEFAULT_PRIORITY 2
#define MAX_TRANSFER_SIZE 0x80000
#define ROTATION_SPEED 0x20000
#define RESET_DELAY OSMillisecondsToTicks(100)
#define COVER_PERIOD OSMillisecondsToTicks(100)

// Offsets on the disc, in words
#define PARTITION_TABLE_ADDRESS 0x40000
#define PARTITION_INFO_ADDRESS (PARTITION_TABLE_ADDRESS + OSRoundUp32B(sizeof(DVDPartitionTable)))
#define BB2_ADDRESS 0x420

#define LOMEM_PARTITION_TYPE (*(u32*)OSPhysicalToCached(0x3194))
#define LOMEM_PARTITION_OFFSET (*(u32*)OSPhysicalToCached(0x3198))

#define FST_READ_SIZE() OSRoundUp32B(BB2.fstLength << (~__DVDLayoutFormat & 2))

#define RETURN_ON_FATAL_INT(intType)                                                                                   \
    if (intType == DVD_LOW_INT_TIMEOUT) {                                                                              \
        stateTimeout();                                                                                                \
        return;                                                                                                        \
    }                                                                                                                  \
    if (intType == DVD_LOW_INT_SECURITY_ERROR) {                                                                       \
        stateSecurityError();                                                                                          \
        return;                                                                                                        \
    }

typedef void (*DVDState)(DVDCommandBlock* block);
typedef void (*DVDCommandChecker)(DVDCommandBlock* block, DVDLowCallback callback);

volatile u16 __OSDeviceCode : 0x800030E6;
volatile u8 __OSLockedFlag : 0x80003187;
volatile u32 __OSLaunchPartitionType : 0x80003194;

const char* __DVDVersion = "<< RVL_SDK - DVD \trelease build: Feb 27 2009 10:01:59 (0x4302_145) >>";

DVDState LastState;
static DVDCommandBlock* executing;
static DVDDiskID* IDShouldBe;
static OSBootInfo* bootInfo;
static volatile u32 CurrCommand;
static void (*CancelCallback)(s32 result, DVDCommandBlock* block);
static volatile u32 CancelLastError;
static u32 LastError;
static volatile BOOL ResetRequired;
static u32 MotorState;
static volatile OSTime LastResetEnd;
static u32 __DVDNumTmdBytes __attribute__((aligned(32)));
static DVDPartitionTable* GameToc;
static DVDPartition* PartInfo;
static DVDPartition* BootGameInfo;
static volatile BOOL Prepared;
static volatile u32 __BS2DVDLowIntType;
static int DVDInitialized;
volatile u32 __DVDLayoutFormat;
static volatile BOOL PreparingCover;
static volatile u32 ChangedDisc;
static volatile u32 MotorStopped;
static volatile u32 WaitingForCoverClose;
static volatile u32 WaitingForCoverOpen;
static volatile u32 Breaking;
static BOOL FirstTimeInBootrom;
static volatile s32 NumInternalRetry;
static volatile u32 ResumeFromHere;
static volatile u32 Canceling;
static BOOL FatalErrorFlag;
static volatile BOOL PausingFlag;
static volatile BOOL PauseFlag;
static BOOL autoInvalidation = TRUE;
volatile u32 CommandInfoCounter = 0;

static void defaultOptionalCommandChecker(DVDCommandBlock* block, DVDLowCallback callback);
static DVDCommandChecker checkOptionalCommand = defaultOptionalCommandChecker;

static DVDBB2 BB2 __attribute__((aligned(32)));
static DVDDiskID CurrDiskID __attribute__((aligned(32)));
static DVDCommandBlock DummyCommandBlock;
static OSAlarm ResetAlarm;
static OSAlarm CoverAlarm;
static u8 __DVDGameTocBuffer[OSRoundUp32B(sizeof(DVDPartitionTable) * 4)] __attribute__((aligned(32)));
static u8 __DVDPartInfoBuffer[OSRoundUp32B(sizeof(DVDPartition) * 4)] __attribute__((aligned(32)));
static u8 __DVDTmdBuffer[OSRoundUp32B(sizeof(ESTitleMeta))] __attribute__((aligned(64)));
static u8 __DVDTicketViewBuffer[OSRoundUp32B(sizeof(ESTicketView))] __attribute__((aligned(32)));
static OSAlarm FatalAlarm;
DVDCommandBlock __DVDStopMotorCommandBlock;
DVDCommandBlock __DVDRestartMotorCommandBlock;

static void stateReadingFST(void);
static void cbForStateReadingFST(u32 intType);
static void cbForStateError(u32 intType);
static void cbForStoreErrorCode1(s32 result, DVDCommandBlock* block);
static void stateError(u32 error);
static void cbForStoreErrorCode2(s32 result, DVDCommandBlock* block);
static void stateTimeout(void);
static void stateSecurityError(void);
static void stateGettingError(void);
static void cbForStoreErrorCode3(s32 result, DVDCommandBlock* block);
static void cbForStateGettingError(u32 intType);
static void cbForUnrecoveredError(u32 intType);
static void cbForUnrecoveredErrorRetry(u32 intType);
static void stateGoToRetry(void);
static void cbForStateGoToRetry(u32 intType);
static void stateCheckID(void);
static void cbForStateReadingTOC(u32 intType);
static void stateReadingTOC(DVDCommandBlock* block);
static void cbForStateReadingPartitionInfo(u32 intType);
static void stateReadingPartitionInfo(DVDCommandBlock* block);
static void cbForStateOpenPartition(u32 intType);
static void stateOpenPartition(DVDCommandBlock* block);
static void cbForStateOpenPartition2(u32 intType);
static void stateOpenPartition2(DVDCommandBlock* block);
static void stateCheckID2(DVDCommandBlock* block);
static void cbForStateCheckID1(u32 intType);
static void cbForStateCheckID2(u32 intType);
static void stateCoverClosed(void);
static void cbForStateReset(u32 intType);
static void stateDownRotation(DVDCommandBlock* block);
static void cbForStateDownRotation(u32 intType);
static void stateCoverClosed_CMD(DVDCommandBlock* block);
static void cbForStateCoverClosed(u32 intType);
static void cbForPrepareCoverRegister(u32 intType);
static void stateMotorStopped(void);
static void cbForStateMotorStopped(u32 intType);
static void stateReady(void);
static void stateBusy(DVDCommandBlock* block);
static void cbForStateBusy(u32 intType);
static void cbForCancelSync(s32 result, DVDCommandBlock* block);
static void Callback(s32 result, DVDCommandBlock* block);
static BOOL __DVDLowBreak(void);

void StampCommand(u32 command, u32 offset, u32 length) {
    BOOL enabled = OSDisableInterrupts();

    if (CommandInfoCounter >= DVD_ERROR_COMMANDS) {
        CommandInfoCounter = 0;
    }
    __ErrorInfo.lastCommand[CommandInfoCounter].command = command;
    __ErrorInfo.lastCommand[CommandInfoCounter].offset = offset;
    __ErrorInfo.lastCommand[CommandInfoCounter].length = length;
    __ErrorInfo.lastCommand[CommandInfoCounter].tick = OSGetTick();
    CommandInfoCounter++;
    OSRestoreInterrupts(enabled);
}

static void StampIntType(u32 intType) {
    BOOL enabled = OSDisableInterrupts();

    if (CommandInfoCounter == 0) {
        __ErrorInfo.lastCommand[DVD_ERROR_COMMANDS - 1].intType = intType;
    } else {
        __ErrorInfo.lastCommand[CommandInfoCounter - 1].intType = intType;
    }
    OSRestoreInterrupts(enabled);
}

static void defaultOptionalCommandChecker(DVDCommandBlock* block, DVDLowCallback callback) {
}

void DVDInit(void) {
    DVDDiskID* id;
    s32 error;

    if (!DVDInitialized) {
        OSRegisterVersion(__DVDVersion);
        DVDInitialized = TRUE;
        DVDLowInit();

        if (!__OSInIPL && __OSLockedFlag == OS_LOCKED) {
            error = ESP_InitLib();
            if (error == ES_ERR_OK) {
                error = ESP_DiGetTicketView(NULL, (ESTicketView*)__DVDTicketViewBuffer);
            }
            if (error == ES_ERR_OK) {
                error = ESP_DiGetTmd(NULL, &__DVDNumTmdBytes);
            }
            if (error == ES_ERR_OK) {
                error = ESP_DiGetTmd((ESTitleMeta*)__DVDTmdBuffer, &__DVDNumTmdBytes);
            }
            ESP_CloseLib();
        }

        __DVDFSInit();
        __DVDClearWaitingQueue();
        MotorState = MOTOR_RUNNING;
        bootInfo = (void*)OSPhysicalToCached(0);
        IDShouldBe = &bootInfo->diskId;
        OSInitThreadQueue(&__DVDThreadQueue);
        DVDLowUnmaskStatusInterrupts();
        DVDLowMaskCoverInterrupt();

        if (bootInfo->magic == BOOT_MAGIC_JTAG) {
        } else if (bootInfo->magic == BOOT_MAGIC_BOOTROM) {
        } else {
            FirstTimeInBootrom = TRUE;
        }

        memset(&__ErrorInfo, 0, sizeof(DVDErrorInfo));
        id = (DVDDiskID*)OSPhysicalToCached(0);
        memcpy(__ErrorInfo.gameName, id->gameName, 4);
        __ErrorInfo.diskNumber = id->diskNumber;
        __ErrorInfo.gameVersion = id->gameVersion;
        __DVDLayoutFormat = 0;
        DVDSetAutoFatalMessaging(TRUE);
    }
}

static void stateReadingFST(void) {
    LastState = (DVDState)stateReadingFST;
    if (bootInfo->fstMaxLength < BB2.fstLength) {
        OSPanic("dvd.c", 1090, "DVDChangeDisk(): FST in the new disc is too big.   ");
    }

    DVDLowClearCoverInterrupt(NULL);
    StampCommand(DVD_COMMAND_READ, BB2.fstPosition >> __DVDLayoutFormat, FST_READ_SIZE());
    DVDLowRead(bootInfo->fstLocation, FST_READ_SIZE(), BB2.fstPosition >> __DVDLayoutFormat, cbForStateReadingFST);
}

static u32 DmaCommand[1] = {0xFFFFFFFF};

static void cbForStateReadingFST(u32 intType) {
    DVDCommandBlock* finished;

    StampIntType(intType);
    RETURN_ON_FATAL_INT(intType);

    if (intType & DVD_LOW_INT_TC) {
        NumInternalRetry = 0;
        __DVDFSInit();
        finished = executing;
        executing = &DummyCommandBlock;
        finished->state = DVD_STATE_END;
        if (finished->callback) {
            finished->callback(DVD_RESULT_GOOD, finished);
        }
        stateReady();
        return;
    }
    stateGettingError();
}

static void FatalAlarmHandler(OSAlarm* alarm, OSContext* context) {
    __DVDPrintFatalMessage();
}

static void cbForStateError(u32 intType) {
    DVDCommandBlock* finished;

    if (__DVDGetAutoFatalMessaging()) {
        OSCreateAlarm(&FatalAlarm);
        OSSetAlarm(&FatalAlarm, 1, FatalAlarmHandler);
    } else {
        executing->state = DVD_STATE_FATAL_ERROR;
        RETURN_ON_FATAL_INT(intType);

        FatalErrorFlag = TRUE;
        finished = executing;
        executing = &DummyCommandBlock;
        if (finished->callback) {
            finished->callback(DVD_RESULT_FATAL_ERROR, finished);
        }
        if (Canceling) {
            Canceling = FALSE;
            if (CancelCallback) {
                CancelCallback(DVD_RESULT_GOOD, finished);
            }
        }
        stateReady();
    }
}

static void cbForStoreErrorCode1(s32 result, DVDCommandBlock* block) {
    DVDLowStopMotor(FALSE, FALSE, cbForStateError);
}

static void stateError(u32 error) {
    __DVDStoreErrorCode(error, cbForStoreErrorCode1);
}

static void cbForStoreErrorCode2(s32 result, DVDCommandBlock* block) {
    DVDLowSetSpinupFlag(FALSE);
    DVDLowReset(cbForStateError);
    ResetRequired = FALSE;
    ResumeFromHere = RESUME_NONE;
}

static void stateTimeout(void) {
    __DVDStoreErrorCode(ERROR_TIMEOUT, cbForStoreErrorCode2);
}

static void stateSecurityError(void) {
    __DVDStoreErrorCode(ERROR_SECURITY, cbForStoreErrorCode2);
}

static void stateGettingError(void) {
    StampCommand(DVD_COMMAND_REQUEST_ERROR, 0, 0);
    DVDLowRequestError(cbForStateGettingError);
}

static u32 CategorizeError(u32 error) {
    if (error == ERROR_MOTOR_STOPPED) {
        LastError = error;
        return ERROR_FATAL;
    }

    error &= ERROR_REASON_MASK;
    if (error == ERROR_MEDIUM_CHANGED || error == ERROR_NOT_READY || error == ERROR_INVALID_FIELD ||
        error == ERROR_MEDIUM_REMOVED) {
        return ERROR_NEEDS_USER;
    }
    if (error == ERROR_INVALID_COMMAND &&
        (executing->command == DVD_COMMAND_SET_MAXIMUM_ROTATION || LastState == stateDownRotation)) {
        return ERROR_NEEDS_USER;
    }

    NumInternalRetry++;
    if (NumInternalRetry == 2) {
        if (error == LastError) {
            LastError = error;
            return ERROR_FATAL;
        }
        LastError = error;
        return ERROR_STOP_AND_RETRY;
    }

    LastError = error;
    if (error == ERROR_UNRECOVERED_READ || executing->command == DVD_COMMAND_READID) {
        return ERROR_STOP_AND_RETRY;
    }
    return ERROR_RETRY;
}

static BOOL CheckCancel(u32 resume) {
    DVDCommandBlock* finished;

    if (Canceling) {
        ResumeFromHere = resume;
        Canceling = FALSE;
        finished = executing;
        executing = &DummyCommandBlock;
        finished->state = DVD_STATE_CANCELED;
        if (finished->callback) {
            finished->callback(DVD_RESULT_CANCELED, finished);
        }
        if (CancelCallback) {
            CancelCallback(DVD_RESULT_GOOD, finished);
        }
        stateReady();
        return TRUE;
    }
    return FALSE;
}

static void cbForStoreErrorCode3(s32 result, DVDCommandBlock* block) {
    stateGoToRetry();
}

static void cbForStateGettingError(u32 intType) {
    u32 error;
    u32 status;
    u32 category;
    u32 resume;

    StampIntType(intType);
    RETURN_ON_FATAL_INT(intType);

    if (intType & DVD_LOW_INT_DE) {
        stateError(ERROR_UNEXPECTED);
        return;
    }

    error = DVDLowGetImmBufferReg();
    status = error & ERROR_STATE_MASK;
    category = CategorizeError(error);
    if (category == ERROR_FATAL) {
        stateError(error);
        return;
    }

    if (category == ERROR_STOP_AND_RETRY || category == ERROR_RETRY) {
        resume = RESUME_NONE;
    } else {
        if (status == ERROR_STATE_COVER_OPEN) {
            resume = RESUME_COVER_OPEN;
        } else if (status == ERROR_STATE_DISK_CHANGE) {
            resume = RESUME_COVER_CLOSED;
        } else if (status == ERROR_STATE_NO_DISK) {
            resume = RESUME_NO_DISK;
        } else if (status == ERROR_STATE_READY) {
            if (error == ERROR_INVALID_FIELD) {
                resume = RESUME_WRONG_DISK;
            } else {
                resume = RESUME_ERROR;
            }
        } else {
            resume = RESUME_ERROR;
        }
    }
    if (CheckCancel(resume)) {
        return;
    }

    if (category == ERROR_STOP_AND_RETRY) {
        __DVDStoreErrorCode(error, cbForStoreErrorCode3);
        return;
    }
    if (category == ERROR_RETRY) {
        if ((error & ERROR_REASON_MASK) == ERROR_UNRECOVERED_READ) {
            StampCommand(DVD_COMMAND_SEEK, executing->offset, 0);
            DVDLowSeek(executing->offset, cbForUnrecoveredError);
        } else {
            LastState(executing);
        }
        return;
    }

    if (status == ERROR_STATE_COVER_OPEN) {
        executing->state = DVD_STATE_COVER_OPEN;
        stateMotorStopped();
        return;
    } else if (status == ERROR_STATE_DISK_CHANGE) {
        executing->state = DVD_STATE_COVER_CLOSED;
        stateCoverClosed();
        return;
    } else if (status == ERROR_STATE_NO_DISK) {
        executing->state = DVD_STATE_NO_DISK;
        stateMotorStopped();
        return;
    } else if (status == ERROR_STATE_READY) {
        if (error == ERROR_INVALID_FIELD) {
            StampCommand(DVD_COMMAND_STOP_MOTOR, 0, 0);
            DVDLowStopMotor(FALSE, FALSE, cbForStateCheckID1);
            return;
        } else {
            stateError(ERROR_UNEXPECTED);
            return;
        }
    } else {
        stateError(ERROR_UNEXPECTED);
        return;
    }
}

static void cbForUnrecoveredError(u32 intType) {
    StampIntType(intType);
    RETURN_ON_FATAL_INT(intType);

    if (intType & DVD_LOW_INT_TC) {
        stateGoToRetry();
        return;
    }
    StampCommand(DVD_COMMAND_REQUEST_ERROR, 0, 0);
    DVDLowRequestError(cbForUnrecoveredErrorRetry);
}

static void cbForUnrecoveredErrorRetry(u32 intType) {
    StampIntType(intType);
    RETURN_ON_FATAL_INT(intType);

    if (intType & DVD_LOW_INT_DE) {
        stateError(ERROR_UNEXPECTED);
    } else {
        stateError(DVDLowGetImmBufferReg());
    }
}

static void stateGoToRetry(void) {
    StampCommand(DVD_COMMAND_STOP_MOTOR, 0, 0);
    DVDLowStopMotor(FALSE, FALSE, cbForStateGoToRetry);
}

static void cbForStateGoToRetry(u32 intType) {
    StampIntType(intType);
    RETURN_ON_FATAL_INT(intType);

    if (intType & DVD_LOW_INT_DE) {
        stateError(ERROR_UNEXPECTED);
        return;
    }

    NumInternalRetry = 0;
    if (CurrCommand == DVD_COMMAND_BSREAD || CurrCommand == DVD_COMMAND_READID ||
        CurrCommand == DVD_COMMAND_AUDIO_BUFFER_CONFIG || CurrCommand == DVD_COMMAND_UNENCRYPTED_READ ||
        CurrCommand == DVD_COMMAND_OPEN_PARTITION || CurrCommand == DVD_COMMAND_GET_PARTITION_PARAMS ||
        CurrCommand == DVD_COMMAND_OPEN_PARTITION_WITH_PARAMS || CurrCommand == DVD_COMMAND_BS_CHANGE_DISK ||
        CurrCommand == DVD_COMMAND_SET_MAXIMUM_ROTATION) {
        ResetRequired = TRUE;
    }
    if (!CheckCancel(RESUME_RETRY)) {
        executing->state = DVD_STATE_RETRY;
        stateMotorStopped();
    }
}

static void stateCheckID(void) {
    switch (CurrCommand) {
        case DVD_COMMAND_CHANGE_DISK:
            ChangedDisc = FALSE;
            if (DVDCompareDiskID(&CurrDiskID, executing->id)) {
                memcpy(IDShouldBe, &CurrDiskID, sizeof(DVDDiskID));
                executing->state = DVD_STATE_BUSY;
                DCInvalidateRange(&BB2.bootFilePosition, sizeof(DVDBB2));
                NumInternalRetry = 0;
                stateReadingTOC(executing);
            } else {
                StampCommand(DVD_COMMAND_STOP_MOTOR, 0, 0);
                DVDLowStopMotor(FALSE, FALSE, cbForStateCheckID1);
            }
            break;
        default:
            if (memcmp(&CurrDiskID, IDShouldBe, sizeof(DVDDiskID)) != 0) {
                StampCommand(DVD_COMMAND_STOP_MOTOR, 0, 0);
                DVDLowStopMotor(FALSE, FALSE, cbForStateCheckID1);
            } else {
                NumInternalRetry = 0;
                stateReadingTOC(executing);
            }
            break;
    }
}

static void cbForStateReadingTOC(u32 intType) {
    StampIntType(intType);
    RETURN_ON_FATAL_INT(intType);

    if (intType & DVD_LOW_INT_TC) {
        NumInternalRetry = 0;
        GameToc = (DVDPartitionTable*)__DVDGameTocBuffer;
        stateReadingPartitionInfo(executing);
    } else {
        stateGettingError();
    }
}

static void stateReadingTOC(DVDCommandBlock* block) {
    DVDLowClearCoverInterrupt(NULL);
    StampCommand(DVD_COMMAND_UNENCRYPTED_READ, PARTITION_TABLE_ADDRESS >> 2, OSRoundUp32B(sizeof(DVDPartitionTable)));
    DVDLowUnencryptedRead(__DVDGameTocBuffer, OSRoundUp32B(sizeof(DVDPartitionTable)), PARTITION_TABLE_ADDRESS >> 2,
                          cbForStateReadingTOC);
}

static void cbForStateReadingPartitionInfo(u32 intType) {
    StampIntType(intType);
    RETURN_ON_FATAL_INT(intType);

    if (intType & DVD_LOW_INT_TC) {
        s16 i;

        NumInternalRetry = 0;
        PartInfo = (DVDPartition*)__DVDPartInfoBuffer;
        BootGameInfo = NULL;
        if (LOMEM_PARTITION_OFFSET) {
            BootGameInfo = PartInfo;
            BootGameInfo->type = LOMEM_PARTITION_TYPE;
            BootGameInfo->offset = LOMEM_PARTITION_OFFSET;
        } else {
            for (i = 0; i < GameToc->count; i++) {
                if (PartInfo->type == __OSLaunchPartitionType) {
                    BootGameInfo = PartInfo;
                }
                PartInfo++;
            }
        }

        if (BootGameInfo) {
            switch (CurrCommand) {
                case DVD_COMMAND_CHANGE_DISK:
                    NumInternalRetry = 0;
                    stateOpenPartition(executing);
                    break;
                default:
                    NumInternalRetry = 0;
                    stateOpenPartition2(executing);
                    break;
            }
        } else {
            if (!CheckCancel(RESUME_WRONG_DISK)) {
                executing->state = DVD_STATE_WRONG_DISK;
                stateMotorStopped();
            }
        }
    } else {
        stateGettingError();
    }
}

static void stateReadingPartitionInfo(DVDCommandBlock* block) {
    DVDLowClearCoverInterrupt(NULL);
    StampCommand(DVD_COMMAND_UNENCRYPTED_READ, PARTITION_INFO_ADDRESS >> 2, OSRoundUp32B(sizeof(DVDPartition)));
    DVDLowUnencryptedRead(__DVDPartInfoBuffer, OSRoundUp32B(sizeof(DVDPartition)), PARTITION_INFO_ADDRESS >> 2,
                          cbForStateReadingPartitionInfo);
}

// Changing discs loads the file system of the new one
static void cbForStateOpenPartition(u32 intType) {
    StampIntType(intType);
    RETURN_ON_FATAL_INT(intType);

    if (intType & DVD_LOW_INT_TC) {
        NumInternalRetry = 0;
        stateCheckID2(executing);
    } else {
        stateGettingError();
    }
}

static void stateOpenPartition(DVDCommandBlock* block) {
    DVDLowClearCoverInterrupt(NULL);
    StampCommand(DVD_COMMAND_OPEN_PARTITION, BootGameInfo->offset, 0);
    if (__OSLockedFlag == OS_LOCKED) {
        DVDLowOpenPartitionWithTmdAndTicketView(BootGameInfo->offset, (ESTicketView*)__DVDTicketViewBuffer,
                                                __DVDNumTmdBytes, (ESTitleMeta*)__DVDTmdBuffer, 0, NULL,
                                                cbForStateOpenPartition);
    } else {
        DVDLowOpenPartition(BootGameInfo->offset, NULL, 0, NULL, (ESTitleMeta*)__DVDTmdBuffer,
                            cbForStateOpenPartition);
    }
}

// The same disc as before goes on with the interrupted command
static void cbForStateOpenPartition2(u32 intType) {
    StampIntType(intType);
    RETURN_ON_FATAL_INT(intType);

    if (intType & DVD_LOW_INT_TC) {
        NumInternalRetry = 0;
        if (!CheckCancel(RESUME_NONE)) {
            executing->state = DVD_STATE_BUSY;
            stateBusy(executing);
        }
    } else {
        stateGettingError();
    }
}

static void stateOpenPartition2(DVDCommandBlock* block) {
    DVDLowClearCoverInterrupt(NULL);
    StampCommand(DVD_COMMAND_OPEN_PARTITION, BootGameInfo->offset, 0);
    if (__OSLockedFlag == OS_LOCKED) {
        DVDLowOpenPartitionWithTmdAndTicketView(BootGameInfo->offset, (ESTicketView*)__DVDTicketViewBuffer,
                                                __DVDNumTmdBytes, (ESTitleMeta*)__DVDTmdBuffer, 0, NULL,
                                                cbForStateOpenPartition2);
    } else {
        DVDLowOpenPartition(BootGameInfo->offset, NULL, 0, NULL, (ESTitleMeta*)__DVDTmdBuffer,
                            cbForStateOpenPartition2);
    }
}

static void stateCheckID2(DVDCommandBlock* block) {
    DVDLowClearCoverInterrupt(NULL);
    StampCommand(DVD_COMMAND_READ, (u32)(BB2_ADDRESS >> 2), OSRoundUp32B(sizeof(DVDBB2)));
    DVDLowRead(&BB2, OSRoundDown32B(sizeof(DVDBB2)), (u32)(BB2_ADDRESS >> 2), cbForStateCheckID2);
}

static void cbForStateCheckID1(u32 intType) {
    StampIntType(intType);
    RETURN_ON_FATAL_INT(intType);

    if (intType & DVD_LOW_INT_DE) {
        stateError(ERROR_UNEXPECTED);
        return;
    }
    NumInternalRetry = 0;
    if (CheckCancel(RESUME_WRONG_DISK) == FALSE) {
        executing->state = DVD_STATE_WRONG_DISK;
        stateMotorStopped();
    }
}

static void cbForStateCheckID2(u32 intType) {
    StampIntType(intType);
    RETURN_ON_FATAL_INT(intType);

    if (intType & DVD_LOW_INT_TC) {
        NumInternalRetry = 0;
        stateReadingFST();
        return;
    }
    stateGettingError();
}

static void stateCoverClosed(void) {
    DVDCommandBlock* finished;

    MotorState = MOTOR_NEEDS_RESET;
    switch (CurrCommand) {
        case DVD_COMMAND_BSREAD:
        case DVD_COMMAND_READID:
        case DVD_COMMAND_AUDIO_BUFFER_CONFIG:
        case DVD_COMMAND_BS_CHANGE_DISK:
        case DVD_COMMAND_UNENCRYPTED_READ:
        case DVD_COMMAND_OPEN_PARTITION:
        case DVD_COMMAND_SET_MAXIMUM_ROTATION:
        case DVD_COMMAND_GET_PARTITION_PARAMS:
        case DVD_COMMAND_OPEN_PARTITION_WITH_PARAMS:
            __DVDClearWaitingQueue();
            finished = executing;
            executing = &DummyCommandBlock;
            if (finished->callback) {
                finished->callback(DVD_RESULT_COVER_CLOSED, finished);
            }
            stateReady();
            break;
        case DVD_COMMAND_RESET:
            MotorState = MOTOR_RUNNING;
        case DVD_COMMAND_CLOSE_PARTITION:
        case DVD_COMMAND_GET_COVER_STATUS:
        case DVD_COMMAND_CHECK_DISK:
            executing->state = DVD_STATE_BUSY;
            stateBusy(executing);
            break;
        case DVD_COMMAND_READ:
        case DVD_COMMAND_SEEK:
            if (__OSInIPL) {
                break;
            }
        default:
            MotorState = MOTOR_RUNNING;
            DVDLowSetSpinupFlag(TRUE);
            DVDLowReset(cbForStateReset);
            break;
    }
}

static void ResetAlarmHandler(OSAlarm* alarm, OSContext* context) {
    if (__OSDeviceCode == DEVICE_CODE_NEEDS_SLOW_ROTATION) {
        LastState = stateDownRotation;
        stateDownRotation(executing);
    } else {
        DCInvalidateRange(&CurrDiskID, sizeof(DVDDiskID));
        LastState = stateCoverClosed_CMD;
        stateCoverClosed_CMD(executing);
    }
}

static void cbForStateReset(u32 intType) {
    RETURN_ON_FATAL_INT(intType);

    if (intType & DVD_LOW_INT_TC) {
        LastResetEnd = __OSGetSystemTime();
        ResetRequired = FALSE;
        ResumeFromHere = RESUME_NONE;
        OSCreateAlarm(&ResetAlarm);
        OSSetAlarm(&ResetAlarm, RESET_DELAY, ResetAlarmHandler);
    } else {
        stateGettingError();
    }
}

static void stateDownRotation(DVDCommandBlock* block) {
    DVDLowClearCoverInterrupt(NULL);
    StampCommand(DVD_COMMAND_SET_MAXIMUM_ROTATION, 0, 0);
    DVDLowSetMaximumRotation(ROTATION_SPEED, cbForStateDownRotation);
}

static void cbForStateDownRotation(u32 intType) {
    StampIntType(intType);
    RETURN_ON_FATAL_INT(intType);

    if (intType & DVD_LOW_INT_TC) {
        DCInvalidateRange(&CurrDiskID, sizeof(DVDDiskID));
        LastState = stateCoverClosed_CMD;
        stateCoverClosed_CMD(executing);
    } else {
        stateGettingError();
    }
}

static void stateCoverClosed_CMD(DVDCommandBlock* block) {
    if (CurrCommand == DVD_COMMAND_CHECK_DISK_ID) {
        NumInternalRetry = 0;
        if (!CheckCancel(RESUME_NONE)) {
            executing->state = DVD_STATE_BUSY;
            stateBusy(executing);
        }
    } else {
        DVDLowClearCoverInterrupt(NULL);
        StampCommand(DVD_COMMAND_READID, 0, sizeof(DVDDiskID));
        DVDLowReadDiskID(&CurrDiskID, cbForStateCoverClosed);
    }
}

static void cbForStateCoverClosed(u32 intType) {
    StampIntType(intType);
    RETURN_ON_FATAL_INT(intType);

    if (intType & DVD_LOW_INT_TC) {
        NumInternalRetry = 0;
        stateCheckID();
        return;
    }
    stateGettingError();
}

static void cbForPrepareCoverRegister(u32 intType) {
    PreparingCover = FALSE;
    if (WaitingForCoverClose) {
        if (!(DVDLowGetCoverRegister() & DVD_LOW_COVER_OPENED)) {
            OSCancelAlarm(&CoverAlarm);
            WaitingForCoverClose = FALSE;
            cbForStateMotorStopped(DVD_LOW_INT_COVER);
        }
        return;
    }

    if (DVDLowGetCoverRegister() & DVD_LOW_COVER_OPENED) {
        WaitingForCoverOpen = FALSE;
        WaitingForCoverClose = TRUE;
        if (MotorState == MOTOR_STOPPED) {
            executing->state = DVD_STATE_NO_INPUT;
        } else {
            executing->state = DVD_STATE_COVER_OPEN;
        }
    } else if (DVDLowGetCoverRegister() & DVD_LOW_COVER_CHANGED) {
        OSCancelAlarm(&CoverAlarm);
        WaitingForCoverOpen = FALSE;
        DVDLowClearCoverInterrupt(NULL);
        cbForStateMotorStopped(DVD_LOW_INT_COVER);
    }
}

static void CoverAlarmHandler(OSAlarm* alarm, OSContext* context) {
    if (!PreparingCover) {
        PreparingCover = TRUE;
        DVDLowPrepareCoverRegister(cbForPrepareCoverRegister);
    }
}

static void stateMotorStopped(void) {
    MotorState = MOTOR_NEEDS_RESET;
    if (WaitingForCoverOpen || WaitingForCoverClose) {
        return;
    }
    WaitingForCoverOpen = TRUE;
    OSCreateAlarm(&CoverAlarm);
    OSSetPeriodicAlarm(&CoverAlarm, OSGetTick(), COVER_PERIOD, CoverAlarmHandler);
}

static void cbForStateMotorStopped(u32 intType) {
    WaitingForCoverClose = FALSE;
    if (CurrCommand == DVD_COMMAND_CHANGE_DISK) {
        ChangedDisc = TRUE;
    }
    if (MotorState == MOTOR_STOPPED) {
        if (executing) {
            executing->state = DVD_STATE_NO_INPUT;
        }
        return;
    }

    DVDLowMaskCoverInterrupt();
    if (executing) {
        executing->state = DVD_STATE_COVER_CLOSED;
        stateCoverClosed();
    } else {
        ResumeFromHere = RESUME_MOTOR_STOPPED;
    }
}

// Starts the next command of the queue
static void stateReady(void) {
    DVDCommandBlock* finished;

    if (PauseFlag != FALSE) {
        PausingFlag = TRUE;
        executing = NULL;
        return;
    }
    if (__DVDCheckWaitingQueue() == FALSE) {
        executing = NULL;
        return;
    }

    executing = __DVDPopWaitingQueue();
    if (FatalErrorFlag) {
        executing->state = DVD_STATE_FATAL_ERROR;
        finished = executing;
        executing = &DummyCommandBlock;
        if (finished->callback) {
            finished->callback(DVD_RESULT_FATAL_ERROR, finished);
        }
        stateReady();
        return;
    }

    CurrCommand = executing->command;
    if (CurrCommand == DVD_COMMAND_RESET || CurrCommand == DVD_COMMAND_INQUIRY ||
        CurrCommand == DVD_COMMAND_CLOSE_PARTITION) {
        ResumeFromHere = RESUME_NONE;
    }

    if (ResumeFromHere != RESUME_NONE) {
        switch (ResumeFromHere) {
            case RESUME_RETRY:
                executing->state = DVD_STATE_RETRY;
                stateMotorStopped();
                break;
            case RESUME_NO_DISK:
                executing->state = DVD_STATE_NO_DISK;
                stateMotorStopped();
                break;
            case RESUME_COVER_OPEN:
                executing->state = DVD_STATE_COVER_OPEN;
                stateMotorStopped();
                break;
            case RESUME_WRONG_DISK:
            case RESUME_COVER_CLOSED:
            case RESUME_MOTOR_STOPPED:
                executing->state = DVD_STATE_COVER_CLOSED;
                stateCoverClosed();
                break;
            case RESUME_ERROR:
                stateError(CancelLastError);
                break;
        }
        ResumeFromHere = RESUME_NONE;
        return;
    }

    switch (MotorState) {
        case MOTOR_STOPPED:
            if (MotorStopped) {
                executing->state = DVD_STATE_NO_INPUT;
            } else {
                executing->state = DVD_STATE_COVER_CLOSED;
                stateCoverClosed();
            }
            break;
        case MOTOR_RUNNING:
            executing->state = DVD_STATE_BUSY;
            stateBusy(executing);
            break;
        case MOTOR_NEEDS_RESET:
        default:
            stateCoverClosed();
            break;
    }
}

static void stateBusy(DVDCommandBlock* block) {
    DVDCommandBlock* finished;

    LastState = stateBusy;
    switch (block->command) {
        case DVD_COMMAND_READID:
        case DVD_COMMAND_SEEK:
        case DVD_COMMAND_CHANGE_DISK:
        case DVD_COMMAND_BS_CHANGE_DISK:
        case DVD_COMMAND_INQUIRY:
        case DVD_COMMAND_AUDIO_BUFFER_CONFIG:
        case DVD_COMMAND_STOP_MOTOR:
        case DVD_COMMAND_OPEN_PARTITION:
        case DVD_COMMAND_SET_MAXIMUM_ROTATION:
        case DVD_COMMAND_GET_PARTITION_PARAMS:
        case DVD_COMMAND_OPEN_PARTITION_WITH_PARAMS:
            StampCommand(block->command, block->offset, block->length);
            break;
        default:
            break;
    }

    switch (block->command) {
        case DVD_COMMAND_READID:
            DVDLowClearCoverInterrupt(NULL);
            block->currTransferSize = sizeof(DVDDiskID);
            DVDLowReadDiskID(block->addr, cbForStateBusy);
            break;
        case DVD_COMMAND_READ:
        case DVD_COMMAND_BSREAD:
            if (block->length == 0) {
                finished = executing;
                executing = &DummyCommandBlock;
                finished->state = DVD_STATE_END;
                if (finished->callback) {
                    finished->callback(DVD_RESULT_GOOD, finished);
                }
                stateReady();
            } else {
                DVDLowClearCoverInterrupt(NULL);
                block->currTransferSize = (block->length - block->transferredSize > MAX_TRANSFER_SIZE)
                                              ? MAX_TRANSFER_SIZE
                                              : (block->length - block->transferredSize);
                StampCommand(block->command, block->offset + (block->transferredSize >> 2), block->currTransferSize);
                DVDLowRead((void*)((u8*)block->addr + block->transferredSize), block->currTransferSize,
                           block->offset + (block->transferredSize >> 2), cbForStateBusy);
            }
            break;
        case DVD_COMMAND_SEEK:
            DVDLowClearCoverInterrupt(NULL);
            DVDLowSeek(block->offset, cbForStateBusy);
            break;
        case DVD_COMMAND_CHANGE_DISK:
            DVDLowStopMotor(FALSE, FALSE, cbForStateBusy);
            break;
        case DVD_COMMAND_BS_CHANGE_DISK:
            DVDLowStopMotor(FALSE, FALSE, cbForStateBusy);
            break;
        case DVD_COMMAND_AUDIO_BUFFER_CONFIG:
            DVDLowClearCoverInterrupt(NULL);
            DVDLowAudioBufferConfig(block->offset, block->length, cbForStateBusy);
            break;
        case DVD_COMMAND_INQUIRY:
            DVDLowClearCoverInterrupt(NULL);
            block->currTransferSize = sizeof(DVDDriveInfo);
            DVDLowInquiry(block->addr, cbForStateBusy);
            break;
        case DVD_COMMAND_STOP_MOTOR:
            DVDLowClearCoverInterrupt(NULL);
            DVDLowStopMotor(FALSE, FALSE, cbForStateBusy);
            break;
        case DVD_COMMAND_RESET:
            DVDLowSetSpinupFlag(TRUE);
            DVDLowReset(cbForStateBusy);
            break;
        case DVD_COMMAND_UNENCRYPTED_READ:
            if (block->length == 0) {
                finished = executing;
                executing = &DummyCommandBlock;
                finished->state = DVD_STATE_END;
                if (finished->callback) {
                    finished->callback(DVD_RESULT_GOOD, finished);
                }
                stateReady();
            } else {
                DVDLowClearCoverInterrupt(NULL);
                block->currTransferSize = (block->length - block->transferredSize > MAX_TRANSFER_SIZE)
                                              ? MAX_TRANSFER_SIZE
                                              : (block->length - block->transferredSize);
                StampCommand(block->command, block->offset + (block->transferredSize >> 2), block->currTransferSize);
                DVDLowUnencryptedRead((void*)((u8*)block->addr + block->transferredSize), block->currTransferSize,
                                      block->offset + (block->transferredSize >> 2), cbForStateBusy);
            }
            break;
        case DVD_COMMAND_OPEN_PARTITION:
            DVDLowClearCoverInterrupt(NULL);
            DVDLowOpenPartition(block->offset, NULL, 0, NULL, (ESTitleMeta*)block->addr, cbForStateBusy);
            break;
        case DVD_COMMAND_CLOSE_PARTITION:
            DVDLowClearCoverInterrupt(NULL);
            DVDLowClosePartition(cbForStateBusy);
            break;
        case DVD_COMMAND_GET_COVER_STATUS:
            DVDLowPrepareCoverRegister(cbForStateBusy);
            break;
        case DVD_COMMAND_CHECK_DISK:
            DVDLowPrepareCoverRegister(cbForStateBusy);
            break;
        case DVD_COMMAND_SET_MAXIMUM_ROTATION:
            DVDLowClearCoverInterrupt(NULL);
            DVDLowSetMaximumRotation(ROTATION_SPEED, cbForStateBusy);
            break;
        case DVD_COMMAND_CHECK_DISK_ID:
            DVDLowClearCoverInterrupt(NULL);
            block->addr = &CurrDiskID;
            block->currTransferSize = sizeof(DVDDiskID);
            DVDLowReadDiskID(block->addr, cbForStateBusy);
            break;
        case DVD_COMMAND_GET_PARTITION_PARAMS: {
            DVDPartitionParams* params;

            DVDLowClearCoverInterrupt(NULL);
            params = block->addr;
            // Runs twice, first to get the sizes
            if (!params->tmdSize && !params->certificateSize) {
                DVDLowGetNoDiscBufferSizes(block->offset, &params->tmdSize, &params->certificateSize, cbForStateBusy);
            } else {
                DVDLowGetNoDiscOpenPartitionParams(block->offset, &params->ticket, &params->tmdSize, &params->tmd,
                                                   &params->certificateSize, params->certificates, &params->dataOffset,
                                                   params->h3Hash, cbForStateBusy);
            }
            break;
        }
        case DVD_COMMAND_OPEN_PARTITION_WITH_PARAMS: {
            DVDPartitionParams* params;

            DVDLowClearCoverInterrupt(NULL);
            params = block->addr;
            DVDLowOpenPartitionWithTmdAndTicketView(block->offset, &params->ticketView, params->tmdSize, &params->tmd,
                                                    params->certificateSize, params->certificates, cbForStateBusy);
            break;
        }
        default:
            checkOptionalCommand(block, cbForStateBusy);
            break;
    }
}

static u32 ImmCommand[3] = {0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF};

static BOOL IsImmCommandWithResult(u32 command) {
    u32 i;

    if (command == DVD_COMMAND_REQUEST_AUDIO_ERROR || command == DVD_COMMAND_REQUEST_PLAY_ADDR ||
        command == DVD_COMMAND_REQUEST_START_ADDR || command == DVD_COMMAND_REQUEST_LENGTH) {
        return TRUE;
    }
    for (i = 0; i < sizeof(ImmCommand) / sizeof(ImmCommand[0]); i++) {
        if (command == ImmCommand[i]) {
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL IsDmaCommand(u32 command) {
    u32 i;

    if (command == DVD_COMMAND_READ || command == DVD_COMMAND_BSREAD || command == DVD_COMMAND_READID ||
        command == DVD_COMMAND_UNENCRYPTED_READ || command == DVD_COMMAND_INQUIRY) {
        return TRUE;
    }
    for (i = 0; i < sizeof(DmaCommand) / sizeof(DmaCommand[0]); i++) {
        if (command == DmaCommand[i]) {
            return TRUE;
        }
    }
    return FALSE;
}

static void cbForStateBusy(u32 intType) {
    DVDCommandBlock* finished;

    StampIntType(intType);
    RETURN_ON_FATAL_INT(intType);

    if (CurrCommand == DVD_COMMAND_CHANGE_DISK || CurrCommand == DVD_COMMAND_BS_CHANGE_DISK) {
        if (intType & DVD_LOW_INT_DE) {
            stateError(ERROR_UNEXPECTED);
            return;
        }
        NumInternalRetry = 0;
        if (CurrCommand == DVD_COMMAND_BS_CHANGE_DISK) {
            ResetRequired = TRUE;
        }
        if (CheckCancel(RESUME_MOTOR_STOPPED)) {
            return;
        }
        if (MotorState != MOTOR_STOPPED) {
            executing->state = DVD_STATE_MOTOR_STOPPED;
            stateMotorStopped();
        }
        return;
    }

    if (IsDmaCommand(CurrCommand)) {
        executing->transferredSize +=
            (intType & (DVD_LOW_INT_BREAK | DVD_LOW_INT_TC)) ? executing->currTransferSize : 0;
    }

    if (Breaking) {
        Breaking = FALSE;
        Canceling = FALSE;
        finished = executing;
        executing = &DummyCommandBlock;
        finished->state = DVD_STATE_CANCELED;
        if (finished->callback) {
            finished->callback(DVD_RESULT_CANCELED, finished);
        }
        if (CancelCallback) {
            CancelCallback(DVD_RESULT_GOOD, finished);
        }
        stateReady();
        return;
    }

    if (intType & DVD_LOW_INT_TC) {
        NumInternalRetry = 0;

        if (CurrCommand == DVD_COMMAND_STOP_MOTOR) {
            if (executing->offset) {
                MotorState = MOTOR_STOPPED;
            } else {
                MotorState = MOTOR_NEEDS_RESET;
            }
            finished = executing;
            executing = &DummyCommandBlock;
            finished->state = DVD_STATE_END;
            if (finished->callback) {
                finished->callback(DVD_RESULT_GOOD, finished);
            }
            stateReady();
            return;
        }

        if (CurrCommand == DVD_COMMAND_RESET) {
            LastResetEnd = __OSGetSystemTime();
            ResetRequired = FALSE;
            ResumeFromHere = RESUME_NONE;
            finished = executing;
            executing = &DummyCommandBlock;
            finished->state = DVD_STATE_END;
            if (finished->callback) {
                finished->callback(DVD_RESULT_GOOD, finished);
            }
            stateReady();
            return;
        }

        if (CheckCancel(RESUME_NONE) != FALSE) {
            return;
        }

        if (CurrCommand == DVD_COMMAND_GET_COVER_STATUS) {
            s32 result;
            u32 cover;

            cover = DVDLowGetCoverRegister();
            if (__OSGetSystemTime() - LastResetEnd < RESET_DELAY) {
                result = DVD_COVER_UNKNOWN;
            } else if (cover & DVD_LOW_COVER_OPENED) {
                result = DVD_COVER_OPENED;
            } else {
                result = DVD_COVER_CLOSED;
            }
            finished = executing;
            executing = &DummyCommandBlock;
            finished->state = DVD_STATE_END;
            finished->offset = (u32)result;
            if (finished->callback) {
                finished->callback(result, finished);
            }
            stateReady();
            return;
        }

        if (CurrCommand == DVD_COMMAND_CHECK_DISK) {
            s32 result;
            u32 cover;

            cover = DVDLowGetCoverRegister();
            if (((cover & DVD_LOW_COVER_CHANGED) >> 2) || (cover & DVD_LOW_COVER_OPENED)) {
                result = FALSE;
            } else {
                if (ResumeFromHere != RESUME_NONE) {
                    result = FALSE;
                } else {
                    result = TRUE;
                }
            }
            finished = executing;
            executing = &DummyCommandBlock;
            finished->state = DVD_STATE_END;
            finished->offset = (u32)result;
            if (finished->callback) {
                finished->callback(result, finished);
            }
            stateReady();
            return;
        }

        if (CurrCommand == DVD_COMMAND_CHECK_DISK_ID) {
            if (DVDCompareDiskID(&CurrDiskID, executing->id)) {
                memcpy(IDShouldBe, &CurrDiskID, sizeof(DVDDiskID));
                finished = executing;
                executing = &DummyCommandBlock;
                finished->state = DVD_STATE_END;
                finished->offset = (u32)TRUE;
                if (finished->callback) {
                    finished->callback(TRUE, finished);
                }
                NumInternalRetry = 0;
                stateReady();
                return;
            } else {
                StampCommand(DVD_COMMAND_STOP_MOTOR, 0, 0);
                DVDLowStopMotor(FALSE, FALSE, cbForStateCheckID1);
                return;
            }
        }

        if (CurrCommand == DVD_COMMAND_GET_PARTITION_PARAMS) {
            DVDPartitionParams* params;

            params = (DVDPartitionParams*)executing->addr;
            if (!params->dataOffset) {
                stateBusy(executing);
                return;
            }
            finished = executing;
            executing = &DummyCommandBlock;
            finished->state = DVD_STATE_END;
            if (finished->callback) {
                finished->callback(DVD_RESULT_GOOD, finished);
            }
            stateReady();
            return;
        }

        if (IsDmaCommand(CurrCommand)) {
            if (executing->transferredSize != executing->length) {
                stateBusy(executing);
                return;
            }
            finished = executing;
            executing = &DummyCommandBlock;
            finished->state = DVD_STATE_END;
            if (finished->callback) {
                finished->callback(finished->transferredSize, finished);
            }
            stateReady();
            return;
        } else if (IsImmCommandWithResult(CurrCommand)) {
            s32 result;

            if (CurrCommand == DVD_COMMAND_REQUEST_START_ADDR || CurrCommand == DVD_COMMAND_REQUEST_PLAY_ADDR) {
                result = (s32)(DVDLowGetImmBufferReg() << 2);
            } else {
                result = (s32)DVDLowGetImmBufferReg();
            }
            finished = executing;
            executing = &DummyCommandBlock;
            finished->state = DVD_STATE_END;
            if (finished->callback) {
                finished->callback(result, finished);
            }
            stateReady();
            return;
        } else {
            finished = executing;
            executing = &DummyCommandBlock;
            finished->state = DVD_STATE_END;
            if (finished->callback) {
                finished->callback(DVD_RESULT_GOOD, finished);
            }
            stateReady();
            return;
        }
    } else {
        if (CurrCommand == DVD_COMMAND_INQUIRY) {
            stateError(ERROR_UNEXPECTED);
            return;
        }

        if ((CurrCommand == DVD_COMMAND_READ || CurrCommand == DVD_COMMAND_BSREAD ||
             CurrCommand == DVD_COMMAND_READID || CurrCommand == DVD_COMMAND_UNENCRYPTED_READ ||
             CurrCommand == DVD_COMMAND_INQUIRY) &&
            executing->transferredSize == executing->length) {
            if (CheckCancel(RESUME_NONE)) {
                return;
            }
            finished = executing;
            executing = &DummyCommandBlock;
            finished->state = DVD_STATE_END;
            if (finished->callback) {
                finished->callback((s32)finished->transferredSize, finished);
            }
            stateReady();
            return;
        }
        stateGettingError();
    }
}

static BOOL issueCommand(s32 prio, DVDCommandBlock* block) {
    BOOL enabled;
    BOOL result;

    if (autoInvalidation != FALSE &&
        (block->command == DVD_COMMAND_READ || block->command == DVD_COMMAND_BSREAD ||
         block->command == DVD_COMMAND_READID || block->command == DVD_COMMAND_UNENCRYPTED_READ ||
         block->command == DVD_COMMAND_INQUIRY)) {
        DCInvalidateRange(block->addr, block->length);
    }

    enabled = OSDisableInterrupts();
    block->state = DVD_STATE_WAITING;
    result = __DVDPushWaitingQueue(prio, block);
    if (executing == NULL && PauseFlag == FALSE) {
        stateReady();
    }
    OSRestoreInterrupts(enabled);
    return result;
}

s32 DVDReadAbsAsyncPrio(DVDCommandBlock* block, void* addr, s32 length, u32 offset, DVDCBCallback callback, s32 prio) {
    BOOL result;

    block->command = DVD_COMMAND_READ;
    block->addr = addr;
    block->length = length;
    block->offset = offset;
    block->transferredSize = 0;
    block->callback = callback;
    result = issueCommand(prio, block);
    return result;
}

s32 DVDInquiryAsync(DVDCommandBlock* block, DVDDriveInfo* info, DVDCBCallback callback) {
    BOOL result;

    block->command = DVD_COMMAND_INQUIRY;
    block->addr = info;
    block->length = sizeof(DVDDriveInfo);
    block->transferredSize = 0;
    block->callback = callback;
    result = issueCommand(DEFAULT_PRIORITY, block);
    return result;
}

s32 DVDGetCommandBlockStatus(const DVDCommandBlock* block) {
    BOOL enabled;
    s32 state;
    DVDCommandBlock* next;

    enabled = OSDisableInterrupts();
    if (((volatile DVDCommandBlock*)block)->state == DVD_STATE_COVER_CLOSED) {
        state = DVD_STATE_BUSY;
    } else if (((volatile DVDCommandBlock*)block)->state == DVD_STATE_COVER_OPEN) {
        state = DVD_STATE_NO_DISK;
    } else if (executing == &__DVDStopMotorCommandBlock) {
        next = __DVDGetNextWaitingQueue();
        if (next) {
            if (block == next) {
                state = DVD_STATE_BUSY;
            } else {
                state = ((volatile DVDCommandBlock*)block)->state;
            }
        } else {
            if (block == &__DVDStopMotorCommandBlock) {
                state = DVD_STATE_END;
            } else {
                state = ((volatile DVDCommandBlock*)block)->state;
            }
        }
    } else {
        state = ((volatile DVDCommandBlock*)block)->state;
    }
    OSRestoreInterrupts(enabled);
    return state;
}

s32 DVDGetDriveStatus(void) {
    BOOL enabled = OSDisableInterrupts();
    s32 state;

    if (FatalErrorFlag != FALSE) {
        state = DVD_STATE_FATAL_ERROR;
    } else {
        if (PausingFlag != FALSE) {
            state = DVD_STATE_PAUSING;
        } else {
            if (executing == NULL) {
                state = DVD_STATE_END;
            } else if (executing == &DummyCommandBlock) {
                state = DVD_STATE_END;
            } else {
                state = DVDGetCommandBlockStatus((DVDCommandBlock*)executing);
            }
        }
    }
    OSRestoreInterrupts(enabled);
    return state;
}

BOOL DVDSetAutoInvalidation(BOOL enable) {
    BOOL prev;

    prev = autoInvalidation;
    autoInvalidation = enable;
    return prev;
}

void DVDPause(void) {
    BOOL enabled;

    enabled = OSDisableInterrupts();
    PauseFlag = TRUE;
    if (executing == NULL) {
        PausingFlag = TRUE;
    }
    OSRestoreInterrupts(enabled);
}

void DVDResume(void) {
    BOOL enabled;

    enabled = OSDisableInterrupts();
    PauseFlag = FALSE;
    if (PausingFlag != FALSE) {
        PausingFlag = FALSE;
        stateReady();
    }
    OSRestoreInterrupts(enabled);
}

BOOL DVDCancelAsync(DVDCommandBlock* block, DVDCBCallback callback) {
    BOOL enabled;
    DVDCommandBlock* finished;

    enabled = OSDisableInterrupts();
    switch (block->state) {
        case DVD_STATE_FATAL_ERROR:
        case DVD_STATE_END:
        case DVD_STATE_CANCELED:
            if (callback) {
                callback(DVD_RESULT_GOOD, block);
            }
            break;

        case DVD_STATE_BUSY:
            if (Canceling) {
                OSRestoreInterrupts(enabled);
                return FALSE;
            }
            Canceling = TRUE;
            CancelCallback = callback;
            if (block->command == DVD_COMMAND_BSREAD || block->command == DVD_COMMAND_UNENCRYPTED_READ ||
                block->command == DVD_COMMAND_OPEN_PARTITION || block->command == DVD_COMMAND_GET_PARTITION_PARAMS ||
                block->command == DVD_COMMAND_OPEN_PARTITION_WITH_PARAMS || block->command == DVD_COMMAND_READ) {
                __DVDLowBreak();
            }
            break;

        case DVD_STATE_WAITING:
            __DVDDequeueWaitingQueue(block);
            block->state = DVD_STATE_CANCELED;
            if (block->callback) {
                block->callback(DVD_RESULT_CANCELED, block);
            }
            if (callback) {
                callback(DVD_RESULT_GOOD, block);
            }
            break;

        case DVD_STATE_COVER_CLOSED:
            switch (block->command) {
                case DVD_COMMAND_READID:
                case DVD_COMMAND_BSREAD:
                case DVD_COMMAND_AUDIO_BUFFER_CONFIG:
                case DVD_COMMAND_BS_CHANGE_DISK:
                case DVD_COMMAND_UNENCRYPTED_READ:
                case DVD_COMMAND_OPEN_PARTITION:
                case DVD_COMMAND_SET_MAXIMUM_ROTATION:
                case DVD_COMMAND_GET_PARTITION_PARAMS:
                case DVD_COMMAND_OPEN_PARTITION_WITH_PARAMS:
                    if (callback) {
                        callback(DVD_RESULT_GOOD, block);
                    }
                    break;
                case DVD_COMMAND_READ:
                case DVD_COMMAND_SEEK:
                    if (__OSInIPL) {
                        finished = executing;
                        executing = &DummyCommandBlock;
                        block->state = DVD_STATE_CANCELED;
                        if (block->callback) {
                            block->callback(DVD_RESULT_CANCELED, block);
                        }
                        if (callback) {
                            callback(DVD_RESULT_GOOD, block);
                        }
                        stateReady();
                        break;
                    }
                default:
                    if (Canceling) {
                        OSRestoreInterrupts(enabled);
                        return FALSE;
                    }
                    Canceling = TRUE;
                    CancelCallback = callback;
                    break;
            }
            break;

        case DVD_STATE_NO_DISK:
        case DVD_STATE_COVER_OPEN:
        case DVD_STATE_WRONG_DISK:
        case DVD_STATE_MOTOR_STOPPED:
        case DVD_STATE_RETRY:
            if (!(WaitingForCoverClose || WaitingForCoverOpen)) {
                OSRestoreInterrupts(enabled);
                return FALSE;
            }
            if (WaitingForCoverOpen) {
                OSCancelAlarm(&CoverAlarm);
                WaitingForCoverOpen = FALSE;
            }
            if (block->state == DVD_STATE_NO_DISK) {
                ResumeFromHere = RESUME_NO_DISK;
            }
            if (block->state == DVD_STATE_COVER_OPEN) {
                ResumeFromHere = RESUME_COVER_OPEN;
            }
            if (block->state == DVD_STATE_WRONG_DISK) {
                ResumeFromHere = RESUME_WRONG_DISK;
            }
            if (block->state == DVD_STATE_RETRY) {
                ResumeFromHere = RESUME_RETRY;
            }
            if (block->state == DVD_STATE_MOTOR_STOPPED) {
                ResumeFromHere = RESUME_MOTOR_STOPPED;
            }
            finished = executing;
            executing = &DummyCommandBlock;
            block->state = DVD_STATE_CANCELED;
            if (block->callback) {
                block->callback(DVD_RESULT_CANCELED, block);
            }
            if (callback) {
                callback(DVD_RESULT_GOOD, block);
            }
            stateReady();
            break;

        case DVD_STATE_NO_INPUT:
            finished = executing;
            executing = &DummyCommandBlock;
            block->state = DVD_STATE_CANCELED;
            if (block->callback) {
                block->callback(DVD_RESULT_CANCELED, block);
            }
            if (callback) {
                callback(DVD_RESULT_GOOD, block);
            }
            stateReady();
            break;
    }
    OSRestoreInterrupts(enabled);
    return TRUE;
}

s32 DVDCancel(DVDCommandBlock* block) {
    BOOL result;
    s32 state;
    u32 command;
    BOOL enabled;

    result = DVDCancelAsync((void*)block, cbForCancelSync);
    if (result == FALSE) {
        return DVD_RESULT_FATAL_ERROR;
    }

    enabled = OSDisableInterrupts();
    while (1) {
        state = ((volatile DVDCommandBlock*)block)->state;
        if (state == DVD_STATE_END || state == DVD_STATE_FATAL_ERROR || state == DVD_STATE_CANCELED) {
            break;
        }
        if (state == DVD_STATE_COVER_CLOSED) {
            command = ((volatile DVDCommandBlock*)block)->command;
            if (command == DVD_COMMAND_BSREAD || command == DVD_COMMAND_READID ||
                command == DVD_COMMAND_AUDIO_BUFFER_CONFIG || command == DVD_COMMAND_UNENCRYPTED_READ ||
                command == DVD_COMMAND_OPEN_PARTITION || command == DVD_COMMAND_GET_PARTITION_PARAMS ||
                command == DVD_COMMAND_OPEN_PARTITION_WITH_PARAMS || command == DVD_COMMAND_BS_CHANGE_DISK ||
                command == DVD_COMMAND_SET_MAXIMUM_ROTATION) {
                break;
            }
        }
        OSSleepThread(&__DVDThreadQueue);
    }
    OSRestoreInterrupts(enabled);
    return DVD_RESULT_GOOD;
}

static void cbForCancelSync(s32 result, DVDCommandBlock* block) {
    OSWakeupThread(&__DVDThreadQueue);
}

BOOL DVDCancelAllAsync(DVDCBCallback callback) {
    BOOL enabled;
    DVDCommandBlock* block;
    BOOL result;

    enabled = OSDisableInterrupts();
    DVDPause();
    while ((block = __DVDPopWaitingQueue())) {
        DVDCancelAsync(block, NULL);
    }
    if (executing) {
        result = DVDCancelAsync(executing, callback);
    } else {
        result = TRUE;
        if (callback) {
            callback(DVD_RESULT_GOOD, NULL);
        }
    }
    DVDResume();
    OSRestoreInterrupts(enabled);
    return result;
}

DVDDiskID* DVDGetCurrentDiskID(void) {
    return (void*)OSPhysicalToCached(0);
}

static void __BS2DVDLowCallback(u32 intType) {
    __BS2DVDLowIntType = intType;
}

u32 __DVDGetCoverStatus(void) {
    u32 cover;

    __BS2DVDLowIntType = 0;
    DVDLowPrepareCoverRegister(__BS2DVDLowCallback);
    while (!__BS2DVDLowIntType) {
    }
    if (!(__BS2DVDLowIntType & DVD_LOW_INT_TC)) {
        return DVD_COVER_UNKNOWN;
    }

    cover = DVDLowGetCoverRegister();
    if (__OSGetSystemTime() - LastResetEnd < RESET_DELAY) {
        return DVD_COVER_UNKNOWN;
    } else if (cover & DVD_LOW_COVER_OPENED) {
        return DVD_COVER_OPENED;
    } else {
        return DVD_COVER_CLOSED;
    }
}

void __DVDResetWithNoSpinup(void) {
    __BS2DVDLowIntType = 0;
    DVDLowSetSpinupFlag(FALSE);
    DVDLowReset(__BS2DVDLowCallback);
    while (!__BS2DVDLowIntType) {
    }
}

void __DVDPrepareResetAsync(DVDCBCallback callback) {
    BOOL enabled;

    enabled = OSDisableInterrupts();
    __DVDClearWaitingQueue();
    if (Canceling) {
        CancelCallback = callback;
    } else {
        if (executing) {
            executing->callback = NULL;
        }
        DVDCancelAllAsync(callback);
    }
    OSRestoreInterrupts(enabled);
}

static void Callback(s32 result, DVDCommandBlock* block) {
    Prepared = TRUE;
}

void __DVDPrepareReset(void) {
    OSDisableInterrupts();
    Prepared = FALSE;
    __DVDPrepareResetAsync(Callback);
    OSEnableInterrupts();
    while (!(Prepared == TRUE)) {
    }
}

BOOL __DVDTestAlarm(const OSAlarm* alarm) {
    if (alarm == &ResetAlarm) {
        return TRUE;
    }
    return __DVDLowTestAlarm(alarm);
}

static BOOL __DVDLowBreak(void) {
    Breaking = TRUE;
    return TRUE;
}

// The Wii drive needs no help from VI to rest
BOOL __DVDStopMotorAsync(DVDCommandBlock* block, DVDCBCallback callback) {
    return TRUE;
}

void __DVDRestartMotor(void) {
}
