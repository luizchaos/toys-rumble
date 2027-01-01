#include "nw4r/snd_sequence.h"
#include "revolution/os.h"

namespace nw4r {
namespace snd {
namespace detail {

// The numbers of the variables: of the music, of all of them, and of the track
const int GLOBAL_VARIABLE_MIN = SeqPlayer::VARIABLE_NUM;
const int TRACK_VARIABLE_MIN = GLOBAL_VARIABLE_MIN + SeqPlayer::GLOBAL_VARIABLE_NUM;
const int TRACK_VARIABLE_MAX = TRACK_VARIABLE_MIN + SeqTrack::VARIABLE_NUM;

bool MmlParser::sIsPrintVarEnabled;

MmlSeqTrack::ParseResult MmlParser::Parse(MmlSeqTrack* track, bool doNoteOn) const {
    SeqPlayer* player = track->GetSeqPlayer();
    SeqTrack::ParserTrackParam& params = track->GetParserTrackParam();
    ArgType argType;
    ArgType arg2Type = ARG_NONE;
    bool hasArgType = false;
    bool doesRun = true;

    u32 command = ReadByte(&params.current);
    if (command == COMMAND_IF) {
        command = ReadByte(&params.current);
        doesRun = params.cmpFlag != false;
    }
    if (command == COMMAND_ARG2_S16) {
        command = ReadByte(&params.current);
        arg2Type = ARG_S16;
    } else if (command == COMMAND_ARG2_RANDOM) {
        command = ReadByte(&params.current);
        arg2Type = ARG_RANDOM;
    } else if (command == COMMAND_ARG2_VARIABLE) {
        command = ReadByte(&params.current);
        arg2Type = ARG_VARIABLE;
    }
    if (command == COMMAND_RANDOM) {
        command = ReadByte(&params.current);
        argType = ARG_RANDOM;
        hasArgType = true;
    } else if (command == COMMAND_VARIABLE) {
        command = ReadByte(&params.current);
        argType = ARG_VARIABLE;
        hasArgType = true;
    }

    if (!(command & COMMAND_MASK)) {
        u8 velocity = ReadByte(&params.current);
        s32 length = ReadArg(&params.current, player, track, hasArgType ? argType : ARG_VMIDI);
        int key = command + params.transpose;
        if (!doesRun) {
            return SeqTrack::PARSE_RESULT_CONTINUE;
        }
        key = ut::Clamp(key, 0, 127);
        if (!params.isMuted && doNoteOn) {
            NoteOnCommandProc(track, key, velocity, length > 0 ? length : -1, params.tie);
        }
        if (params.noteWait) {
            params.wait = length;
            if (length == 0) {
                params.waitsNoteFinish = true;
            }
        }
    } else {
        s32 arg1 = 0;
        s32 arg2 = 0;
        switch (command & COMMAND_GROUP_MASK) {
        case 0x80:
            switch (command) {
            case COMMAND_WAIT: {
                s32 wait = ReadArg(&params.current, player, track, hasArgType ? argType : ARG_VMIDI);
                if (doesRun) {
                    params.wait = wait;
                }
                break;
            }
            case COMMAND_PROGRAM:
                arg1 = ReadArg(&params.current, player, track, hasArgType ? argType : ARG_VMIDI);
                if (doesRun) {
                    CommandProc(track, command, arg1, arg2);
                }
                break;
            case COMMAND_OPEN_TRACK: {
                u8 index = ReadByte(&params.current);
                u32 offset = Read24(&params.current);
                if (doesRun) {
                    arg1 = index;
                    arg2 = offset;
                    CommandProc(track, command, arg1, arg2);
                }
                break;
            }
            case COMMAND_JUMP: {
                u32 offset = Read24(&params.current);
                if (doesRun) {
                    arg1 = offset;
                    CommandProc(track, command, arg1, arg2);
                }
                break;
            }
            case COMMAND_CALL: {
                u32 offset = Read24(&params.current);
                if (doesRun) {
                    arg1 = offset;
                    CommandProc(track, command, arg1, arg2);
                }
                break;
            }
            }
            break;
        case 0xB0:
        case 0xC0:
        case 0xD0: {
            u8 arg = ReadArg(&params.current, player, track, hasArgType ? argType : ARG_U8);
            if (arg2Type != ARG_NONE) {
                arg2 = ReadArg(&params.current, player, track, arg2Type);
            }
            if (!doesRun) {
                break;
            }
            switch (command) {
            case COMMAND_TRANSPOSE:
            case COMMAND_PITCH_BEND:
                arg1 = *reinterpret_cast<s8*>(&arg);
                break;
            default:
                arg1 = *reinterpret_cast<u8*>(&arg);
                break;
            }
            CommandProc(track, command, arg1, arg2);
            break;
        }
        case 0x90:
            if (doesRun) {
                CommandProc(track, command, arg1, arg2);
            }
            break;
        case 0xE0:
            arg1 = static_cast<s16>(ReadArg(&params.current, player, track, hasArgType ? argType : ARG_S16));
            if (doesRun) {
                CommandProc(track, command, arg1, arg2);
            }
            break;
        case 0xF0:
            switch (command) {
            case COMMAND_ALLOC_TRACK:
                Read16(&params.current);
                break;
            case COMMAND_END:
                if (doesRun) {
                    return SeqTrack::PARSE_RESULT_FINISH;
                }
                break;
            case COMMAND_EXTENDED: {
                u32 extended = ReadByte(&params.current);
                switch (extended & COMMAND_GROUP_MASK) {
                case EXTENDED_USER_PROC:
                    arg1 = static_cast<u16>(ReadArg(&params.current, player, track, hasArgType ? argType : ARG_S16));
                    if (doesRun) {
                        CommandProc(track, (command << 8) + extended, arg1, arg2);
                    }
                    break;
                case EXTENDED_GROUP_ARITHMETIC:
                case EXTENDED_GROUP_COMPARE:
                    arg1 = ReadByte(&params.current);
                    arg2 = static_cast<s16>(ReadArg(&params.current, player, track, hasArgType ? argType : ARG_S16));
                    if (doesRun) {
                        CommandProc(track, (command << 8) + extended, arg1, arg2);
                    }
                    break;
                }
                // And then the default, which does nothing with it
            }
            default:
                if (doesRun) {
                    CommandProc(track, command, arg1, arg2);
                }
                break;
            }
            break;
        case 0xA0:
            break;
        }
    }
    return SeqTrack::PARSE_RESULT_CONTINUE;
}

void MmlParser::CommandProc(MmlSeqTrack* track, u32 command, s32 arg1, s32 arg2) const {
    SeqPlayer* player = track->GetSeqPlayer();
    SeqTrack::ParserTrackParam& params = track->GetParserTrackParam();
    SeqPlayer::ParserPlayerParam& playerParams = player->GetParserPlayerParam();

    if (command <= COMMAND_MAX) {
        switch (command) {
        case COMMAND_TEMPO:
            playerParams.tempo = ut::Clamp<int>(arg1, TEMPO_MIN, TEMPO_MAX);
            break;
        case COMMAND_TIMEBASE:
            playerParams.timebase = arg1;
            break;
        case COMMAND_PROGRAM:
            if (arg1 < 0x10000) {
                params.program = arg1 & 0xFFFF;
            }
            break;
        case COMMAND_MUTE:
            track->SetMute(static_cast<SeqMute>(arg1));
            break;
        case COMMAND_VOLUME:
            params.volume.SetTarget(arg1, arg2);
            break;
        case COMMAND_VOLUME2:
            params.volume2 = arg1;
            break;
        case COMMAND_VELOCITY_RANGE:
            params.velocityRange = arg1;
            break;
        case COMMAND_PLAYER_VOLUME:
            playerParams.volume = arg1;
            break;
        case COMMAND_TRANSPOSE:
            params.transpose = arg1;
            break;
        case COMMAND_PITCH_BEND:
            params.pitchBend.SetTarget(arg1, arg2);
            break;
        case COMMAND_BEND_RANGE:
            params.bendRange = arg1;
            break;
        case COMMAND_PAN:
            params.pan.SetTarget(arg1 - PAN_CENTER, arg2);
            break;
        case COMMAND_START_PAN:
            params.startPan = arg1 - PAN_CENTER;
            break;
        case COMMAND_SURROUND_PAN:
            params.surroundPan.SetTarget(arg1, arg2);
            break;
        case COMMAND_PRIORITY:
            params.priority = arg1;
            break;
        case COMMAND_NOTE_WAIT:
            params.noteWait = arg1;
            break;
        case COMMAND_PORTAMENTO_TIME:
            params.portamentoTime = arg1;
            break;
        case COMMAND_LFO_DEPTH:
            params.lfo.depth = static_cast<u8>(arg1) / 128.0f;
            break;
        case COMMAND_LFO_SPEED:
            params.lfo.speed = static_cast<u8>(arg1) * (100.0f / 256.0f);
            break;
        case COMMAND_LFO_TARGET:
            params.lfoTarget = arg1;
            break;
        case COMMAND_LFO_RANGE:
            params.lfo.range = arg1;
            break;
        case COMMAND_LFO_DELAY:
            params.lfo.delay = arg1 * 5;
            break;
        case COMMAND_SWEEP_PITCH:
            params.sweepPitch = arg1 / 64.0f;
            break;
        case COMMAND_ATTACK:
            params.attack = arg1;
            break;
        case COMMAND_DECAY:
            params.decay = arg1;
            break;
        case COMMAND_SUSTAIN:
            params.sustain = arg1;
            break;
        case COMMAND_RELEASE:
            params.release = arg1;
            break;
        case COMMAND_ENV_HOLD:
            params.hold = arg1 & 0xFF;
            break;
        case COMMAND_RESET_ENVELOPE:
            params.attack = SeqTrack::ENVELOPE_INVALID;
            params.decay = SeqTrack::ENVELOPE_INVALID;
            params.sustain = SeqTrack::ENVELOPE_INVALID;
            params.release = SeqTrack::ENVELOPE_INVALID;
            params.hold = SeqTrack::ENVELOPE_INVALID;
            break;
        case COMMAND_DAMPER:
            params.hasDamper = static_cast<u8>(arg1) >= 64;
            break;
        case COMMAND_TIE:
            params.tie = arg1;
            track->ReleaseAllChannel(-1);
            track->FreeAllChannel();
            break;
        case COMMAND_MONOPHONIC:
            params.isMonophonic = arg1;
            if (params.isMonophonic) {
                track->ReleaseAllChannel(-1);
                track->FreeAllChannel();
            }
            break;
        case COMMAND_PORTAMENTO:
            params.portamentoKey = arg1 + params.transpose;
            params.hasPortamento = true;
            break;
        case COMMAND_PORTAMENTO_SWITCH:
            params.hasPortamento = arg1 != 0;
            break;
        case COMMAND_LPF_FREQUENCY:
            params.lpfFrequency = (arg1 - 64) / 64.0f;
            break;
        case COMMAND_BIQUAD_TYPE:
            params.biquadType = arg1;
            break;
        case COMMAND_BIQUAD_VALUE:
            params.biquadValue = arg1 / 127.0f;
            break;
        case COMMAND_FX_SEND_A:
            params.fxSends[AUX_A] = arg1;
            break;
        case COMMAND_FX_SEND_B:
            params.fxSends[AUX_B] = arg1;
            break;
        case COMMAND_FX_SEND_C:
            params.fxSends[AUX_C] = arg1;
            break;
        case COMMAND_MAIN_SEND:
            params.mainSend = arg1;
            break;
        case COMMAND_PRINT_VARIABLE:
            if (sIsPrintVarEnabled) {
                const volatile s16* variable = GetVariablePtr(player, track, arg1);
                OSReport("#%08x[%d]: printvar %sVAR_%d(%d) = %d\n", player, track->GetPlayerTrackNo(),
                         arg1 >= TRACK_VARIABLE_MIN    ? "T"
                         : arg1 >= GLOBAL_VARIABLE_MIN ? "G"
                                                       : "",
                         arg1 >= TRACK_VARIABLE_MIN    ? arg1 - TRACK_VARIABLE_MIN
                         : arg1 >= GLOBAL_VARIABLE_MIN ? arg1 - GLOBAL_VARIABLE_MIN
                                                       : arg1,
                         arg1, *variable);
            }
            break;
        case COMMAND_OPEN_TRACK: {
            SeqTrack* newTrack = player->GetPlayerTrack(arg1);
            if (newTrack == NULL) {
                break;
            }
            if (newTrack == track) {
                break;
            }
            newTrack->Close();
            newTrack->SetSeqData(params.base, arg2);
            newTrack->Open();
            break;
        }
        case COMMAND_JUMP:
            params.current = params.base + arg1;
            break;
        case COMMAND_CALL: {
            if (params.callStackDepth >= SeqTrack::CALL_STACK_DEPTH) {
                break;
            }
            SeqTrack::CallStack* entry = &params.callStack[params.callStackDepth];
            entry->address = params.current;
            entry->isLoop = false;
            params.callStackDepth++;
            params.current = params.base + arg1;
            break;
        }
        case COMMAND_RETURN: {
            SeqTrack::CallStack* entry = NULL;
            while (params.callStackDepth) {
                params.callStackDepth--;
                if (!params.callStack[params.callStackDepth].isLoop) {
                    entry = &params.callStack[params.callStackDepth];
                    break;
                }
            }
            if (entry == NULL) {
                break;
            }
            params.current = entry->address;
            break;
        }
        case COMMAND_LOOP_START: {
            if (params.callStackDepth >= SeqTrack::CALL_STACK_DEPTH) {
                break;
            }
            SeqTrack::CallStack* entry = &params.callStack[params.callStackDepth];
            entry->address = params.current;
            entry->loopCount = arg1;
            entry->isLoop = true;
            params.callStackDepth++;
            break;
        }
        case COMMAND_LOOP_END: {
            if (params.callStackDepth == 0) {
                break;
            }
            SeqTrack::CallStack* entry = &params.callStack[params.callStackDepth - 1];
            if (!entry->isLoop) {
                break;
            }
            // 0: forever
            u8 loopCount = entry->loopCount;
            if (loopCount != 0 && --loopCount == 0) {
                params.callStackDepth--;
            } else {
                entry->loopCount = loopCount;
                params.current = entry->address;
            }
            break;
        }
        }
    } else if (command <= EXTENDED_MAX) {
        u32 extended = command & 0xFF;
        volatile s16* variable = NULL;
        if ((extended & 0xF0) == EXTENDED_GROUP_ARITHMETIC || (extended & 0xF0) == EXTENDED_GROUP_COMPARE) {
            variable = GetVariablePtr(player, track, arg1);
            if (variable == NULL) {
                return;
            }
        }
        switch (extended) {
        case EXTENDED_SET:
            *variable = arg2;
            break;
        case EXTENDED_ADD:
            *variable += arg2;
            break;
        case EXTENDED_SUBTRACT:
            *variable -= arg2;
            break;
        case EXTENDED_MULTIPLY:
            *variable *= arg2;
            break;
        case EXTENDED_DIVIDE:
            if (arg2 != 0) {
                *variable /= arg2;
            }
            break;
        case EXTENDED_SHIFT:
            if (arg2 >= 0) {
                *variable <<= arg2;
            } else {
                *variable >>= -arg2;
            }
            break;
        case EXTENDED_RANDOM: {
            bool isNegative = false;
            if (arg2 < 0) {
                isNegative = true;
                arg2 = static_cast<s16>(-arg2);
            }
            s32 random = Util::CalcRandom();
            random *= arg2 + 1;
            random >>= 16;
            if (isNegative) {
                random = -random;
            }
            *variable = random;
            break;
        }
        case EXTENDED_AND:
            *variable &= arg2;
            break;
        case EXTENDED_OR:
            *variable |= arg2;
            break;
        case EXTENDED_XOR:
            *variable ^= arg2;
            break;
        case EXTENDED_NOT:
            *variable = ~static_cast<u16>(arg2);
            break;
        case EXTENDED_MODULO:
            if (arg2 != 0) {
                *variable %= arg2;
            }
            break;
        case EXTENDED_EQUAL:
            params.cmpFlag = *variable == arg2;
            break;
        case EXTENDED_GREATER_EQUAL:
            params.cmpFlag = *variable >= arg2;
            break;
        case EXTENDED_GREATER:
            params.cmpFlag = *variable > arg2;
            break;
        case EXTENDED_LESS_EQUAL:
            params.cmpFlag = *variable <= arg2;
            break;
        case EXTENDED_LESS:
            params.cmpFlag = *variable < arg2;
            break;
        case EXTENDED_NOT_EQUAL:
            params.cmpFlag = *variable != arg2;
            break;
        case EXTENDED_USER_PROC:
            player->CallSeqUserprocCallback(arg1, track);
            break;
        }
    }
}

Channel* MmlParser::NoteOnCommandProc(MmlSeqTrack* track, int key, int velocity, s32 length, bool tie) const {
    return track->NoteOn(key, velocity, length, tie);
}

u16 MmlParser::Read16(const u8** data) const {
    u16 value = ReadByte(data);
    value <<= 8;
    value |= ReadByte(data);
    return value;
}

u32 MmlParser::Read24(const u8** data) const {
    u32 value = ReadByte(data);
    value <<= 8;
    value |= ReadByte(data);
    value <<= 8;
    value |= ReadByte(data);
    return value;
}

// Each byte has 7 bits of the value, and the last one does not have the highest bit
s32 MmlParser::ReadVar(const u8** data) const {
    s32 value = 0;
    u8 byte;
    for (int i = 0;; i++) {
        byte = ReadByte(data);
        value <<= 7;
        value |= byte & 0x7F;
        if (!(byte & 0x80)) {
            break;
        }
    }
    return value;
}

s32 MmlParser::ReadArg(const u8** data, SeqPlayer* player, SeqTrack* track, ArgType type) const {
    s32 value;
    switch (type) {
    case ARG_U8:
        value = ReadByte(data);
        break;
    case ARG_S16:
        value = Read16(data);
        break;
    case ARG_VMIDI:
        value = ReadVar(data);
        break;
    case ARG_VARIABLE: {
        u8 index = ReadByte(data);
        const volatile s16* variable = GetVariablePtr(player, track, index);
        if (variable != NULL) {
            value = *variable;
        }
        break;
    }
    case ARG_RANDOM: {
        s32 random;
        s16 min = Read16(data);
        s16 max = Read16(data);
        random = Util::CalcRandom();
        random *= max - min + 1;
        random >>= 16;
        random += min;
        value = random;
        break;
    }
    }
    return value;
}

volatile s16* MmlParser::GetVariablePtr(SeqPlayer* player, SeqTrack* track, int index) const {
    if (index < TRACK_VARIABLE_MIN) {
        return player->GetVariablePtr(index);
    }
    if (index < TRACK_VARIABLE_MAX) {
        return track->GetVariablePtr(index - TRACK_VARIABLE_MIN);
    }
    return NULL;
}

// The music can start with the tracks that it needs. Returns where the commands start.
u32 MmlParser::ParseAllocTrack(const void* base, u32 offset, u32* trackMask) {
    const u8* data = static_cast<const u8*>(ut::AddOffset(base, offset));
    if (*data != COMMAND_ALLOC_TRACK) {
        *trackMask = 1;
        return offset;
    } else {
        u32 mask = *++data;
        mask <<= 8;
        mask |= *++data;
        *trackMask = mask;
        return offset + 3;
    }
}

} // namespace detail
} // namespace snd
} // namespace nw4r
