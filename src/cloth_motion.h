// What a cloth piece's step gets before the game's own (src/cloth_step.cpp; docs/technical/cloth-step.md): no game memory
// here, so that local_docs/evidence/184_wt_props_ozzy/cloth_feel runs the same code outside the game.
//
// The game's step is a position Verlet: a free particle moves by what it moved in the last step, plus gravity. It keeps
// no speed, only that distance (sub_825F60A0, sub_825F5CB8), and nothing slows it down but the edges' corrections.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <vector>

namespace ghwor::cloth {

using Vec = std::array<double, 3>;

struct Particle {
  Vec pos;      // a pinned one: already where its bones are now
  Vec prev;     // before the last step; a pinned one: where its bones were at the last step
  bool pinned;
};

struct Step {
  double dt;        // this step's length, s
  double last_dt;   // the last one's
  double damping;   // 1/s: how fast the motion against the pins' own dies out (0: as the game)
  Vec pull{};       // an acceleration beside the piece's own gravity, m/s2
};

// The pins as one body that moves in a step: a rotation about the old centre, then the move to the new one.
struct Rigid {
  double r[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  Vec from{}, to{};
  Vec operator()(const Vec& p) const {
    Vec o;
    for (int i = 0; i < 3; ++i) {
      o[i] = to[i];
      for (int j = 0; j < 3; ++j) o[i] += r[i][j] * (p[j] - from[j]);
    }
    return o;
  }
};

// Horn's closed form: the unit quaternion of the largest eigenvalue of the pins' 4x4 matrix, by Jacobi rotations. The
// centres alone with fewer than three pins or with all of them about on a line.
inline Rigid PinsMotion(std::span<const Particle> all) {
  Rigid out;
  size_t n = 0;
  for (const Particle& p : all) {
    if (!p.pinned) continue;
    ++n;
    for (int i = 0; i < 3; ++i) out.from[i] += p.prev[i], out.to[i] += p.pos[i];
  }
  if (!n) return out;
  for (int i = 0; i < 3; ++i) out.from[i] /= double(n), out.to[i] /= double(n);
  double s[3][3] = {}, c[3][3] = {};
  for (const Particle& p : all) {
    if (!p.pinned) continue;
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) {
        s[i][j] += (p.prev[i] - out.from[i]) * (p.pos[j] - out.to[j]);
        c[i][j] += (p.prev[i] - out.from[i]) * (p.prev[j] - out.from[j]);
      }
  }
  // Spread in two directions: the sum of the 2x2 principal minors against the trace squared.
  const double trace = c[0][0] + c[1][1] + c[2][2];
  const double minors = c[0][0] * c[1][1] - c[0][1] * c[1][0] + c[0][0] * c[2][2] - c[0][2] * c[2][0] +
                        c[1][1] * c[2][2] - c[1][2] * c[2][1];
  if (n < 3 || trace < 1e-8 || minors < 1e-3 * trace * trace) return out;
  double a[4][4] = {
      {s[0][0] + s[1][1] + s[2][2], s[1][2] - s[2][1], s[2][0] - s[0][2], s[0][1] - s[1][0]},
      {s[1][2] - s[2][1], s[0][0] - s[1][1] - s[2][2], s[0][1] + s[1][0], s[2][0] + s[0][2]},
      {s[2][0] - s[0][2], s[0][1] + s[1][0], s[1][1] - s[0][0] - s[2][2], s[1][2] + s[2][1]},
      {s[0][1] - s[1][0], s[2][0] + s[0][2], s[1][2] + s[2][1], s[2][2] - s[0][0] - s[1][1]}};
  double v[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
  for (int sweep = 0; sweep < 12; ++sweep) {
    double off = 0;
    for (int p = 0; p < 4; ++p)
      for (int q = p + 1; q < 4; ++q) off += a[p][q] * a[p][q];
    if (off < 1e-24 * trace * trace) break;
    for (int p = 0; p < 4; ++p)
      for (int q = p + 1; q < 4; ++q) {
        if (a[p][q] == 0) continue;
        const double th = (a[q][q] - a[p][p]) / (2 * a[p][q]);
        const double t = (th >= 0 ? 1.0 : -1.0) / (std::fabs(th) + std::sqrt(th * th + 1));
        const double cs = 1 / std::sqrt(t * t + 1), sn = t * cs;
        for (int k = 0; k < 4; ++k) {
          const double x = a[k][p], y = a[k][q];
          a[k][p] = cs * x - sn * y, a[k][q] = sn * x + cs * y;
        }
        for (int k = 0; k < 4; ++k) {
          const double x = a[p][k], y = a[q][k];
          a[p][k] = cs * x - sn * y, a[q][k] = sn * x + cs * y;
        }
        for (int k = 0; k < 4; ++k) {
          const double x = v[k][p], y = v[k][q];
          v[k][p] = cs * x - sn * y, v[k][q] = sn * x + cs * y;
        }
      }
  }
  int best = 0;
  for (int i = 1; i < 4; ++i)
    if (a[i][i] > a[best][best]) best = i;
  const double w = v[0][best], x = v[1][best], y = v[2][best], z = v[3][best];
  const double r[3][3] = {{w * w + x * x - y * y - z * z, 2 * (x * y - w * z), 2 * (x * z + w * y)},
                          {2 * (x * y + w * z), w * w - x * x + y * y - z * z, 2 * (y * z - w * x)},
                          {2 * (x * z - w * y), 2 * (y * z + w * x), w * w - x * x - y * y + z * z}};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) out.r[i][j] = r[i][j];
  return out;
}

// A cut: half of the pins moved more in one step than a body does. A clip starting or ending puts the character in
// another pose, up to a metre away, from one step to the next.
constexpr double kCutDistance = 0.05;  // m
constexpr double kCutSpeed = 7.0;      // m/s

inline bool IsCut(std::span<const Particle> all, double dt) {
  std::vector<double> moved;
  for (const Particle& p : all) {
    if (!p.pinned) continue;
    double d = 0;
    for (int i = 0; i < 3; ++i) d += (p.pos[i] - p.prev[i]) * (p.pos[i] - p.prev[i]);
    moved.push_back(std::sqrt(d));
  }
  if (moved.empty()) return false;
  std::nth_element(moved.begin(), moved.begin() + moved.size() / 2, moved.end());
  const double m = moved[moved.size() / 2];
  return m > kCutDistance && m > kCutSpeed * dt;
}

// The free particles made ready for the game's step; true at a cut.
//   - At a cut they go along with the pins, at rest there: left where they were, their edges pulled them over in one
//     step and the whole pull became speed.
//   - Otherwise the distance of the last step becomes this step's (a step half as long moves them half as far; the game
//     steps 1/30 s always, here a step is as long as the time since the last one), and the part of it that is not the
//     pins' own motion dies out by `damping`.
inline bool Prepare(std::span<Particle> all, const Step& step) {
  const Rigid motion = PinsMotion(all);
  const bool cut = IsCut(all, step.dt);
  const double ratio = step.last_dt > 0 ? std::clamp(step.dt / step.last_dt, 0.05, 20.0) : 1.0;
  const double keep = std::exp(-step.damping * step.dt);
  for (Particle& p : all) {
    if (p.pinned) continue;
    const Vec there = motion(p.pos);
    if (cut) {
      p.pos = p.prev = there;
      continue;
    }
    for (int i = 0; i < 3; ++i) {
      const double own = there[i] - p.pos[i];
      p.prev[i] = p.pos[i] - (own + ((p.pos[i] - p.prev[i]) * ratio - own) * keep + step.pull[i] * step.dt * step.dt);
    }
  }
  return cut;
}

}  // namespace ghwor::cloth
