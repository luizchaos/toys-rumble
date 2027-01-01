#include "nw4r/snd_sequence.h"

namespace nw4r {
namespace snd {
namespace detail {

SeqTrack* MmlSeqTrackAllocator::AllocTrack(SeqPlayer* player) {
    MmlSeqTrack* track = pool_.Alloc();
    if (track != NULL) {
        track->SetSeqPlayer(player);
        track->SetMmlParser(parser_);
    }
    return track;
}

void MmlSeqTrackAllocator::FreeTrack(SeqTrack* track) {
    track->SetSeqPlayer(NULL);
    pool_.Free(static_cast<MmlSeqTrack*>(track));
}

u32 MmlSeqTrackAllocator::Create(void* memory, u32 size) {
    return pool_.Create(memory, size);
}

void MmlSeqTrackAllocator::Destroy(void* memory, u32 size) {
    pool_.Destroy(memory, size);
}

} // namespace detail
} // namespace snd
} // namespace nw4r
