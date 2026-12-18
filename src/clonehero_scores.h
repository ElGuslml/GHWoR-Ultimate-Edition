// ghwor - the Clone Hero songs' scores, in a file of ours and a tag table of ours (local_docs/132, section 13).
#pragma once

#include <cstdint>
#include <map>
#include <string>

namespace rex::kernel {
class ISystemHeap;
}

namespace clonehero_scores {

// From clonehero_songs::Register, once the songs are in the song list: the songs (their keys and ids), the table of
// ours made in guest memory and <app.user_root>\clonehero\scores.txt read. False when the table could not be made
// (the songs' tags are then left out altogether, as without scores).
bool Init(uint8_t* base, rex::kernel::ISystemHeap* memory, const std::map<uint32_t, std::string>& songs);

}  // namespace clonehero_scores
