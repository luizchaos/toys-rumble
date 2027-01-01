#include "nw4r/snd_sequence.h"

namespace nw4r {
namespace snd {
namespace detail {

MmlSeqTrack::MmlSeqTrack() {}

SeqTrack::ParseResult MmlSeqTrack::Parse(bool doNoteOn) {
    return parser_->Parse(this, doNoteOn);
}

} // namespace detail
} // namespace snd
} // namespace nw4r
