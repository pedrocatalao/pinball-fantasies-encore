#pragma once
// Pinball Dreams' ball (PD.EXE), rewritten: its movement through the collision map and the
// flippers' shapes, the bounce, the flippers, gravity, the nudge and the plunger. The state is
// PD.EXE's data segment, the one the rules use (PdRules), so that the referee
// (tools/oracle/dreams.cpp) can compare it byte for byte. The collision maps are the program's
// segment 1450: the two levels' files, and before them the row index made of the level in play.
// Each routine says where it is in the program ("pd:2276").
#include <array>

#include "core/Types.h"
#include "engine/dreams/PdRules.h"

namespace encore::dreams {

class PdPhysics {
 public:
  /// Where the maps stand in their segment (pd:06ed, pd:0708).
  static constexpr u16 kLowerMap = 0x0800, kUpperMap = 0x4680;

  explicit PdPhysics(PdMemory& memory) : m(memory) {}

  /// The map segment: what PD.EXE holds there, then TBLDETLO at kLowerMap and, where the table
  /// has ramps, TBLDETHI at kUpperMap.
  void load(ByteView segment, ByteView lower, ByteView upper);
  /// What the table's set-up says of its flippers (pd:07a9 or 0901, and pd:0cfd), and the
  /// playfield's map in play (pd:01fe). The table is PD.EXE's number.
  void setup(int table);
  /// A frame of the ball: three steps, and where its picture goes (pd:1115).
  void frame();
  /// One of the three, and the picture after the third.
  void step();                                        // pd:2276
  void picture();
  /// The nudge, and too much of it (pd:11d3).
  void nudge();
  /// The plunger, drawn back while its key is down and let go (pd:131e).
  void plunger();
  /// The row index of the map at `map` in the segment (pd:1dda).
  void indexMap(u16 map);
  /// What a number on the map's lines does: gravity, the level, or an event's number (pd:2176).
  u8 mapCode(u8 code);

  const std::array<u8, 0x10000>& maps() const { return maps_; }

  /// What the hands would feel since this was last cleared (not PD.EXE's; the table reads and
  /// clears it): a bumper or a sling that threw the ball, a nudge, and a plunger let go with a
  /// ball on it (how far it was drawn back, 1 to 32).
  struct Felt {
    bool bumper = false, sling = false, nudge = false;
    u8 launch = 0;
  } felt;

 private:
  struct Pos {
    u16 x, y;
  };
  enum class Met { Free, Blocked, Hit };

  u8 b(u16 at) const { return m.b(at); }
  u16 w(u16 at) const { return m.w(at); }
  void b(u16 at, u8 v) { m.b(at, v); }
  void w(u16 at, u16 v) { m.w(at, v); }
  u8 map(u16 at) const { return maps_[at]; }

  u8 stepSize();                                      // pd:222c
  void sweep(u16 flipper, Pos& p);                    // pd:1e15
  bool inShape(u16 shape, Pos p, u8& angle) const;    // pd:1e6c
  Met collide(Pos& p, u8 code, u8& mask);             // pd:1f6b
  bool edge(int flipper, Pos p, u8& angle);           // pd:204a
  bool mapAt(Pos p, u8& surface, u8& angle) const;    // pd:1f00
  bool special(u8 code, u8 angle);                    // pd:212a
  void respond(Pos p, u8 code, u8& count);            // pd:2206, pd:28a6
  void bounce(u8 code);                               // pd:243d
  void surface();                                     // pd:2723
  u16 sine(u8 angle) const;                           // pd:21e8
  u16 divide(u16 bx, u16 dx, u8 shift);               // pd:26d8
  u16 divideSigned(u16 bx, u16 dx, u8 shift);         // pd:2713
  void flippersAndGravity();                          // pd:27e5
  void flipper(u16 at, bool pressed);                 // pd:2842
  void flipperPictures();                             // pd:1a8e
  void sprite(u16 frame, u16 object);                 // pd:4f79

  PdMemory& m;
  std::array<u8, 0x10000> maps_{};
};

}  // namespace encore::dreams
