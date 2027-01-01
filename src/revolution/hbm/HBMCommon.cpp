#include "revolution/hbm/HBMCommon.h"

#include "nw4hbm/lyt.h"
#include "revolution/hbm/HBMAxSound.h"
#include "revolution/hbm/HBMBase.h"
#include "revolution/os/OSBoot.h"

using homebutton::HomeButton;
using nw4hbm::lyt::Layout;

enum AllocatorType {
    ALLOCATOR_GAME,
    ALLOCATOR_LOCAL,
    ALLOCATOR_LAYOUT,
};

static AllocatorType GetAllocatorType(const HBMDataInfo* info);

const char* __HBMVersion = "<< RVL_SDK - HBM \trelease build: Mar  3 2009 13:57:36 (0x4201_142) >>";

static MEMAllocator sAllocator;
MEMAllocator* spAllocator = &sAllocator;

void* HBMAllocMem(u32 size) {
    void* memory = MEMAllocFromAllocator(spAllocator, size);
    return memory;
}

void HBMFreeMem(void* memory) {
    MEMFreeToAllocator(spAllocator, memory);
}

static AllocatorType GetAllocatorType(const HBMDataInfo* info) {
    if (info->pAllocator != NULL) {
        return ALLOCATOR_GAME;
    } else if (info->mem != NULL) {
        return ALLOCATOR_LOCAL;
    } else {
        return ALLOCATOR_LAYOUT;
    }
}

void HBMCreate(const HBMDataInfo* info) {
    if (GetAllocatorType(info) == ALLOCATOR_LOCAL) {
        MEMHeapHandle heap = MEMCreateExpHeapEx(info->mem, info->memSize, 0);
        MEMInitAllocatorForExpHeap(&sAllocator, heap, 32);
        spAllocator = &sAllocator;
    }
    switch (GetAllocatorType(info)) {
    case ALLOCATOR_GAME:
        Layout::SetAllocator(info->pAllocator);
        spAllocator = info->pAllocator;
        break;
    case ALLOCATOR_LOCAL:
        Layout::SetAllocator(spAllocator);
        break;
    case ALLOCATOR_LAYOUT:
        spAllocator = Layout::GetAllocator();
        break;
    }
    HomeButton::createInstance(info);
    HomeButton::getInstance()->create();
}

void HBMDelete() {
    const HBMDataInfo* info = HomeButton::getInstance()->getInfo();
    HomeButton::deleteInstance();
    if (GetAllocatorType(info) == ALLOCATOR_LOCAL) {
        MEMDestroyExpHeap(static_cast<MEMHeapHandle>(spAllocator->heap));
    }
}

void HBMInit() {
    OSRegisterVersion(__HBMVersion);
    HomeButton::getInstance()->init();
}

HBMSelectBtnNum HBMCalc(const HBMControllerData* controllers) {
    HomeButton::getInstance()->calc(controllers);
    return HomeButton::getInstance()->getSelectedButton();
}

void HBMDraw() {
    HomeButton::getInstance()->draw();
}

HBMSelectBtnNum HBMGetSelectBtnNum() {
    return HomeButton::getInstance()->getSelectedButton();
}

void HBMSetAdjustFlag(BOOL adjust) {
    HomeButton::getInstance()->setAdjustFlag(adjust);
}

void HBMStartBlackOut() {
    HomeButton::getInstance()->startBlackOut();
}

BOOL HBMIsReassignedControllers() {
    return HomeButton::getInstance()->isReassigned();
}

void HBMCreateSound(void* soundData, void* memory, u32 memorySize) {
    HomeButton::getInstance()->getInfo();
    homebutton::InitAxSound(soundData, memory, memorySize);
}

void HBMDeleteSound() {
    homebutton::ShutdownAxSound();
}

void HBMUpdateSound() {
    HomeButton::getInstance()->updateSound();
}

void HBMCreateInfoEx(const HBMDataInfoEx* info) {
    HomeButton::getInstance()->createGuide(info);
}
