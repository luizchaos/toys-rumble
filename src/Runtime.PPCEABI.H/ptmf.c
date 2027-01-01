// Pointers to member functions

typedef struct MemberPointer {
    long thisDelta;
    long vtableOffset; // Negative when the function is not virtual
    union {
        void* function;
        long entryOffset;
    };
} MemberPointer;

const MemberPointer __ptmf_null = {0, 0, 0};

// If it is not null
asm long __ptmf_test(register MemberPointer* pointer) {
    nofralloc
    lwz r5, 0(r3)
    lwz r6, 4(r3)
    lwz r7, 8(r3)
    li r3, 1
    cmpwi r5, 0
    cmpwi cr6, r6, 0
    cmpwi cr7, r7, 0
    bnelr
    bnelr cr6
    bnelr cr7
    li r3, 0
    blr
}

// Calls the function of the pointer in r12
asm void __ptmf_scall(...) {
    nofralloc
    lwz r0, 0(r12)
    lwz r11, 4(r12)
    lwz r12, 8(r12)
    add r3, r3, r0
    cmpwi r11, 0
    blt label1
    lwzx r12, r3, r12
    lwzx r12, r12, r11
label1:
    mtctr r12
    bctr
}
