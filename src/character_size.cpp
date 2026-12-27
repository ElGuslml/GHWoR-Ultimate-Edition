// ghwor - a character of another size keeps instruments of the game's own size (GHWT:DE's Scale=, issue #53).
//
// The game's Model_Scale (create_band_member: Obj_EnableScaling, Obj_ApplyScaling) keeps a size in the model's instance
// (+48, its bit 0x10 of +136) and multiplies the model's matrix by it at each draw (sub_8240A020). A band member's
// instrument is a part of that same model, so it takes the size too: a SpongeBob at half his model's size, 1 m wide,
// played a drum kit of half size and still looked like a giant beside it.
//
// Here the size goes into the pose instead, once it is worked out. The pose's job (sub_82606658, on the job threads)
// ends with one matrix a bone, inverse bind x bone in the model's space, 64 bytes each, a row a vector and the
// translation last. Everything after it reads them: the skinning, the strings, the cloth, the cameras' and the
// microphone's bones. For a member with a size:
// - the body's bones are scaled about one point: the model's root for the ones who stand, so that the feet stay on the
//   floor; for a drummer the place of the hands over the kit, so that they reach it (about the floor they would be
//   half way to it, about the stool too low and too far);
// - the drum kit is left alone (bones 114 to 125 of a drummer's skeleton, and its root, which its stands hang from);
// - the sticks, the guitar with its neck and strings, and the microphone keep their size and go where the body's scale
//   takes their own bone: to the hand, or to the same place on the body. A hand on the neck stays on it, since it
//   moves along it towards that bone;
// - the microphone's stand is scaled with the body, as a singer sets it to their height.
// The model's matrix is then left without the size (GHWoRModelScaleHook). Until a member's first pose with it, the
// whole model is scaled as the game does.
//
// Only a band member's skeleton is taken (128 bones, the guitar's at 112): any other object that a script scales is as
// before. A drummer's skeleton has the sticks at 112 and 113, children of the palms; a guitarist's or a singer's has
// the guitar at 112, a child of the root.

#include <rex/kernel/title_runtime.h>
#include <rex/logging/log_category.h>
#include <rex/ppc/context.h>
#include <rex/ppc/hook.h>

#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>

namespace {

// The skeleton: +4 the pose's matrices, +8 its resource (whose +4 is the .ske in memory), +12 the bones' count, +552 a
// 32-byte record a bone (+0 its name).
constexpr uint32_t kSkeletonResource = 8;
constexpr uint32_t kSkeletonBones = 12;
constexpr uint32_t kSkeletonRecords = 552;
constexpr uint32_t kRecordSize = 32;
// The .ske: +20 the parents' names, +36 the inverse bind matrices.
constexpr uint32_t kSkeParents = 20;
constexpr uint32_t kSkeInverseBinds = 36;
// The pose's job: +20 the bones' count, +68 the .ske, +92 the bones' records, +108 the matrices.
constexpr uint32_t kJobBones = 20;
constexpr uint32_t kJobSke = 68;
constexpr uint32_t kJobRecords = 92;
constexpr uint32_t kJobMatrices = 108;
// The model's instance: +48 its size (three floats).
constexpr uint32_t kInstanceScale = 48;

constexpr uint32_t kMemberBones = 128;
constexpr uint32_t kGuitarBodyName = 0x3BB7EE74;  // bone_guitar_body
constexpr uint32_t kGuitarBody = 112;             // a drummer's left stick
constexpr uint32_t kGuitarNeck = 113;             // a drummer's right stick
constexpr uint32_t kGuitarLastString = 121;
constexpr uint32_t kKitFirst = 114, kKitLast = 125;
constexpr uint32_t kMicrophone = 125;

// Where a drummer's hands are over the kit, from its root (meters; the snare and the toms are 0.9 to 1.05 high, 0.45 to
// 0.8 in front of the root, and the stool's seat 0.64 high).
constexpr float kDrummerHands[3] = {0.0f, 0.85f, 0.30f};

struct Vec3 {
  float v[3];
};

struct SizedMember {
  std::atomic<uint32_t> records{0};  // the skeleton's bone records, the key; 0: free
  uint32_t ske = 0;                  // its .ske: another skeleton at the same address is not this one
  bool drummer = false;
  Vec3 scale{};
  Vec3 body_pivot{}, neck_pivot{}, microphone_pivot{};  // the instruments' bones in the bind pose
  bool posed = false;                                   // a pose with the size was made
  uint32_t used = 0;                                    // when it was last drawn, to reuse the oldest
};

constexpr size_t kMaxMembers = 16;
SizedMember g_members[kMaxMembers];
std::atomic<uint32_t> g_member_count{0};
std::mutex g_members_mutex;
uint32_t g_draws = 0;

uint8_t* GuestBase() {
  rex::kernel::TitleRuntime* runtime = REX_RUNTIME();
  return runtime ? runtime->GetMembase().GetBase() : nullptr;
}

uint32_t ReadU32(const uint8_t* p) {
  uint32_t v;
  std::memcpy(&v, p, 4);
  return std::byteswap(v);
}
float ReadF32(const uint8_t* p) { return std::bit_cast<float>(ReadU32(p)); }
void WriteF32(uint8_t* p, float value) {
  const uint32_t v = std::byteswap(std::bit_cast<uint32_t>(value));
  std::memcpy(p, &v, 4);
}

// A bone's place in the bind pose, from its inverse bind matrix (a rotation and a translation).
Vec3 BindPosition(const uint8_t* inverse_binds, uint32_t bone) {
  const uint8_t* m = inverse_binds + bone * 64;
  Vec3 out{};
  for (int row = 0; row < 3; ++row) {
    for (int k = 0; k < 3; ++k) out.v[row] -= ReadF32(m + 48 + k * 4) * ReadF32(m + row * 16 + k * 4);
  }
  return out;
}

Vec3 Transform(const uint8_t* matrix, const Vec3& p) {
  Vec3 out;
  for (int k = 0; k < 3; ++k) {
    out.v[k] = p.v[0] * ReadF32(matrix + k * 4) + p.v[1] * ReadF32(matrix + 16 + k * 4) +
               p.v[2] * ReadF32(matrix + 32 + k * 4) + ReadF32(matrix + 48 + k * 4);
  }
  return out;
}

SizedMember* Find(uint32_t records) {
  for (SizedMember& m : g_members) {
    if (m.records.load(std::memory_order_acquire) == records) return &m;
  }
  return nullptr;
}

// The pose's matrices with the member's size (see the top of the file).
void ScalePose(const SizedMember& member, uint8_t* matrices) {
  const Vec3 center = member.drummer ? Transform(matrices, {{kDrummerHands[0], kDrummerHands[1], kDrummerHands[2]}})
                                     : Transform(matrices, {});
  // How far an instrument's bone is taken by the body's size.
  const auto moved = [&](uint32_t bone, const Vec3& pivot) {
    Vec3 at = Transform(matrices + bone * 64, pivot);
    for (int k = 0; k < 3; ++k) at.v[k] = (at.v[k] - center.v[k]) * (member.scale.v[k] - 1.0f);
    return at;
  };
  const Vec3 body = moved(kGuitarBody, member.body_pivot);
  const Vec3 neck = member.drummer ? moved(kGuitarNeck, member.neck_pivot) : body;
  const Vec3 microphone = member.drummer ? Vec3{} : moved(kMicrophone, member.microphone_pivot);

  for (uint32_t bone = 0; bone < kMemberBones; ++bone) {
    if (member.drummer && (bone == 0 || (bone >= kKitFirst && bone <= kKitLast))) continue;
    uint8_t* m = matrices + bone * 64;
    const Vec3* instrument = nullptr;
    if (bone == kGuitarBody) {
      instrument = &body;
    } else if (bone == kGuitarNeck || (!member.drummer && bone > kGuitarNeck && bone <= kGuitarLastString)) {
      instrument = &neck;
    } else if (!member.drummer && bone == kMicrophone) {
      instrument = &microphone;
    }
    for (int k = 0; k < 3; ++k) {
      uint8_t* translation = m + 48 + k * 4;
      if (instrument) {
        WriteF32(translation, ReadF32(translation) + instrument->v[k]);
        continue;
      }
      const float scale = member.scale.v[k];
      for (int row = 0; row < 3; ++row) WriteF32(m + row * 16 + k * 4, ReadF32(m + row * 16 + k * 4) * scale);
      WriteF32(translation, center.v[k] + (ReadF32(translation) - center.v[k]) * scale);
    }
  }
}

// A member drawn with a size for the first time.
SizedMember* Add(const uint8_t* base, uint32_t skeleton, uint32_t records, const Vec3& scale) {
  const uint32_t resource = ReadU32(base + skeleton + kSkeletonResource);
  const uint32_t ske = resource ? ReadU32(base + resource + 4) : 0;
  if (!ske || ReadU32(base + records + kGuitarBody * kRecordSize) != kGuitarBodyName) return nullptr;
  const uint32_t parents = ReadU32(base + ske + kSkeParents);
  const uint32_t inverse_binds = ReadU32(base + ske + kSkeInverseBinds);
  if (!parents || !inverse_binds) return nullptr;

  SizedMember* slot = nullptr;
  for (SizedMember& m : g_members) {
    if (!m.records.load(std::memory_order_relaxed)) {
      slot = &m;
      break;
    }
    if (!slot || g_draws - m.used > g_draws - slot->used) slot = &m;
  }
  if (!slot->records.load(std::memory_order_relaxed)) g_member_count.fetch_add(1, std::memory_order_relaxed);
  slot->ske = ske;
  slot->scale = scale;
  slot->posed = false;
  slot->drummer = ReadU32(base + parents + kGuitarBody * 4) != ReadU32(base + records);
  slot->body_pivot = BindPosition(base + inverse_binds, kGuitarBody);
  slot->neck_pivot = BindPosition(base + inverse_binds, kGuitarNeck);
  slot->microphone_pivot = BindPosition(base + inverse_binds, kMicrophone);
  slot->records.store(records, std::memory_order_release);
  REXLOG_INFO("[character size] a {} at {:.2f} of the model's size: the body, with the instrument at the game's own",
              slot->drummer ? "drummer" : "band member", scale.v[1]);
  return slot;
}

}  // namespace

// [[midasm_hook]] 0x826066C8 and 0x826066D8 (sub_82606658, the pose's job, after its two ways to work the matrices
// out): r31 = the job's data. On a job thread.
void GHWoRMemberPoseHook(PPCRegister& r31) {
  if (!g_member_count.load(std::memory_order_relaxed)) return;
  uint8_t* base = GuestBase();
  if (!base) return;
  const uint8_t* job = base + r31.u32;
  const uint32_t records = ReadU32(job + kJobRecords);
  if (!records || ReadU32(job + kJobBones) != kMemberBones || !Find(records)) return;
  std::lock_guard lock(g_members_mutex);
  SizedMember* member = Find(records);
  const uint32_t matrices = ReadU32(job + kJobMatrices);
  if (!member || !matrices || member->ske != ReadU32(job + kJobSke)) return;
  ScalePose(*member, base + matrices);
  member->posed = true;
}

// [[midasm_hook]] 0x8240A0D0 (sub_8240A020, a model's draw, before it scales the model's matrix): r10 = not zero when
// the model has a size, r25 = its skeleton or 0, r30 = its instance.
void GHWoRModelScaleHook(PPCRegister& r10, PPCRegister& r25, PPCRegister& r30) {
  if (!r25.u32 || (!r10.u32 && !g_member_count.load(std::memory_order_relaxed))) return;
  uint8_t* base = GuestBase();
  if (!base || ReadU32(base + r25.u32 + kSkeletonBones) != kMemberBones) return;
  const uint32_t records = ReadU32(base + r25.u32 + kSkeletonRecords);
  if (!records) return;

  std::lock_guard lock(g_members_mutex);
  SizedMember* member = Find(records);
  if (!r10.u32) {
    // Another member in the memory of one with a size.
    if (member) {
      member->records.store(0, std::memory_order_release);
      g_member_count.fetch_sub(1, std::memory_order_relaxed);
    }
    return;
  }
  Vec3 scale;
  for (int k = 0; k < 3; ++k) {
    scale.v[k] = ReadF32(base + r30.u32 + kInstanceScale + k * 4);
    if (!std::isfinite(scale.v[k]) || scale.v[k] <= 0.0f) return;
  }
  ++g_draws;
  const uint32_t resource = ReadU32(base + r25.u32 + kSkeletonResource);
  if (member && (!resource || member->ske != ReadU32(base + resource + 4) ||
                 std::memcmp(&member->scale, &scale, sizeof(scale)) != 0)) {
    member->records.store(0, std::memory_order_release);
    g_member_count.fetch_sub(1, std::memory_order_relaxed);
    member = nullptr;
  }
  if (!member) member = Add(base, r25.u32, records, scale);
  if (!member) return;
  member->used = g_draws;
  if (member->posed) r10.u64 = 0;
}
