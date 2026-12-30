#pragma once
// The game's sound driver, as the table and the intro know it through int 66h: it plays the
// table's module, three channels of music and a fourth for the table's effects, and tells the
// table whenever the music comes to a jump, so that the table can say where to go instead.
//
// Written from SB16.SDR (re/fantasy/SB16_SDR.lst). The drivers do not play the module as
// ProTracker would: tempo commands only ever set the ticks to a row, a tick is always a
// fiftieth of a second, and of the effects only these do anything: 0 1 2 3 4 6 9 A B C D E9 F.
// What is not the driver's is the mixing, which is done here at the sound card's own rate.
//
// As on the machines the game was made for, the music is moved on by the sound card: every
// tick of it is played when the card asks for the sound that tick makes, not when the game
// draws a frame. So it goes on evenly whatever the game is doing, and a frame that takes long
// does not break it.
//
// Two things this version does that the driver does not. An effect is heard a fixed time after
// the moment it was asked for (stampTime), wherever the card's helpings of sound fall, rather
// than at the start of the next helping: so every effect is equally late, and a frame run late
// does not bunch its sounds. And an effect that another would cut off goes on to its end on a
// voice of its own, so that a flipper no longer silences a slingshot: two effects at most are
// heard at once, and the same effect again starts over, as in the original.
#include <array>
#include <atomic>
#include <mutex>
#include <vector>

#include "engine/audio/Mixing.h"
#include "engine/data/ModFile.h"
#include "engine/table/Engine.h"

namespace encore {

/// The driver's functions done here, by the number an int 66h is given in AL (SB16.SDR picks
/// the routine at cs:004e).
namespace int66 {
constexpr u8 start = 0x04;             ///< cs:061a
constexpr u8 setMasterVolume = 0x06;   ///< cs:02f8
constexpr u8 position = 0x09;          ///< cs:0265
constexpr u8 stop = 0x0f;              ///< cs:023c
constexpr u8 jump = 0x10;              ///< cs:0201
constexpr u8 playSfx = 0x11;           ///< cs:01db
constexpr u8 load = 0x12;              ///< cs:01b3
constexpr u8 setMusicCallback = 0x13;  ///< cs:01a4: the routine asked at each jump in the song
constexpr u8 status = 0x15;            ///< cs:0171
constexpr u8 ticks = 0x16;             ///< cs:0132
}  // namespace int66

/// Who says where the music goes. It is asked by whoever plays the music, which is the sound
/// card's thread when there is a card.
class Conductor {
 public:
  virtual ~Conductor() = default;
  /// Before each tick: a place to go to at once, or -1.
  virtual int interrupt() { return -1; }
  /// The music has played a pattern through: it would go on to `following`.
  virtual u8 next(u8 following) { return following; }
  /// The callback int66::setMusicCallback gives: the music comes to a jump to `place`; the
  /// place to go to.
  virtual u8 jump(u8 place) { return place; }
};

class MusicDriver : public SoundDriver {
 public:
  /// What int66::status answers here: bit 3 clear, no effect still sounding (SoundDriver).
  static constexpr u8 kStatusQuiet = 7;

  explicit MusicDriver(int outputRate = 48000);

  /// int66::load: the module (a .MOD file's bytes). False if it is not one.
  bool load(ByteView mod);
  /// Who is asked where the music goes; nobody, and it goes where the module says.
  Conductor* conductor = nullptr;

  void effect(u8 sample, u8 note, u8 volume, u8 channel) override;
  u8 jump(u16 position) override;
  void volume(u16 level) override;
  void stop() override;
  u8 start() override;
  u8 status() override { return kStatusQuiet; }

  /// This version's pause: a stop keeps every note where it is, and the next start goes on
  /// from there. (The driver's own stop silences the channels for good.)
  bool holdOnStop = false;
  /// How the music and the sounds are mixed; what plays, and when, is the same every way.
  /// Balanced, this version's own: a sample is read half from its nearest byte, as the driver
  /// takes it, and half from between its bytes (an eight-point windowed sinc); each channel is
  /// heard mostly on its own side and a little on the other; a note's start or a jump in its
  /// loudness is eased over a millisecond and a half rather than clicking; and the bass and the
  /// treble are raised a little. The driver's own (Original) takes the nearest byte and puts
  /// each channel wholly on one side, the first two on the left. Amiga plays them as an Amiga
  /// 500 does (mixVoiceAmiga): each byte held until the next, the first and the last channel on the
  /// left and the middle two on the right (and a fifth of each on the other side), and everything through the
  /// filters on its board.
  void setMixing(Mixing m) { mixing_.store(m, std::memory_order_relaxed); }
  Mixing mixing() const { return mixing_.load(std::memory_order_relaxed); }
  /// int66::position: where the music is: its place in the song and the row there.
  int position() const { return position_; }
  int row() const { return (rowAt_ % 0x300) / 12; }
  /// int66::ticks: fiftieths of a second played.
  u32 ticks() const { return ticks_.load(std::memory_order_acquire); }
  /// The effects asked for from now on belong to this moment, in seconds of the steady clock:
  /// each is heard one helping of sound after it. Never told, they are heard at the next helping.
  void stampTime(double seconds);

  /// The sound card asks for the next `frames` of sound, interleaved left and right: the
  /// music is played on for as long as they last.
  void render(float* out, int frames);
  /// The same with no sound card: the music is moved on by this much time, unheard.
  void pass(double seconds);

 private:
  struct Sample {
    const i8* data = nullptr;
    u16 length = 1, loopStart = 0, loopEnd = 1;
    u8 volume = 0;
    u16 table = 0;  ///< where its finetune's periods begin in the table
  };
  struct Channel {
    const i8* data = nullptr;
    u16 position = 0, fraction = 0;  ///< where in the sample, and the 65536ths past it
    u16 end = 0, loopStart = 0, loops = 0;
    u16 volume = 0;                  ///< in 256ths of a step of the sixty-four
    u16 note = 0;                    ///< where in the table of periods its note is
    i16 period = 0;
    u32 step = 0, arpeggio1 = 0, arpeggio2 = 0;  ///< sample bytes a second, in 65536ths
    i16 slide = 0, portamento = 0, target = 0;
    u16 offset = 0, table = 0;
    u8 vibratoAt = 0, vibratoSpeed = 0, vibratoDepth = 0, retrigger = 0, retriggerLeft = 0;
    bool vibrated = false;
    bool byEffect = false;           ///< the sound it plays was an effect, not the music's
    bool started = false;            ///< its note has just begun (for the balanced mixing)
    float level = 0;                 ///< the loudness heard, easing to the one asked for (balanced)
    enum class Tick { None, Arpeggio, Portamento, Vibrato, VibratoSlide, Slide, Retrigger } tick = Tick::None;
  };

  struct Asked {  ///< an effect waiting to be heard
    u8 sample = 0, note = 0, volume = 0, channel = 0;
    double when = -1;  ///< the moment it belongs to, or -1: at once
  };
  struct Voice {  ///< an effect cut off by the next, playing on to its end
    Channel c;
    u8 channel = 0;  ///< the channel it was cut off on, from nought: its side
    u32 since = 0;
  };

  void renderAt(float* out, int frames, double now);
  void startEffect(const Asked& a);
  void mixVoice(Channel& c, bool left, float* out, std::size_t frames, float master);
  void mixVoiceBalanced(Channel& c, bool left, float* out, std::size_t frames, float master);
  void mixVoiceAmiga(Channel& c, bool left, float* out, std::size_t frames, float master);
  void tick();
  void playRow();
  void trigger(Channel& c, u8 sample, u8 note, u8 effect, u8 param);
  void everyTick(Channel& c);
  void vibrato(Channel& c);
  void slideVolume(Channel& c);
  u32 stepFor(int period) const;
  int periodAt(u16 index) const;
  void mix(float* out, std::size_t frames);

  int rate_;
  std::vector<u8> cells_;                 ///< the patterns, three bytes a note as the driver keeps them
  std::vector<std::vector<i8>> sampleData_;
  std::array<Sample, 31> samples_{};
  std::array<u8, 128> order_{};
  u16 length_ = 0, restart_ = 0;
  u16 position_ = 0;
  std::size_t rowAt_ = 0;                 ///< the next row, as bytes into the patterns
  u8 pendingRow_ = 0;                     ///< 0, or one more than the row a jump goes to
  u8 speed_ = 6, ticksLeft_ = 1, rowSample_ = 0;
  std::atomic<u32> ticks_{0};
  u16 master_ = 0xff;
  bool held_ = false;                     ///< stopped by this version's pause
  bool playing_ = false, loaded_ = false;
  std::atomic<Mixing> mixing_{Mixing::Balanced};
  /// The balanced mixing's tone: a little more bass and treble, the middle as it is. Two
  /// shelving filters (the RBJ cookbook's) on each side, their state carried from one helping
  /// of sound to the next.
  struct Shelf {
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float x1[2]{}, x2[2]{}, y1[2]{}, y2[2]{};
    float run(float x, int side);
  };
  Shelf bass_, treble_;
  void tone(float* out, std::size_t frames);
  /// The Amiga 500's filters, after its sound chip: a resistor and a capacitor that let little
  /// through above 4.4 kHz, and one that keeps out what is below 5 Hz. One pole each, on each
  /// side, their state carried from one helping of sound to the next.
  struct OnePole {
    float g = 0;  ///< how far it goes towards what comes in, each sample
    float y[2]{};
    float run(float x, int side) { return y[side] += g * (x - y[side]); }
  };
  OnePole a500Low_, a500High_;
  void a500(float* out, std::size_t frames);
  std::array<Channel, 4> ch_{};
  bool placed_ = false;                   ///< the place to go to has been said: nobody is asked about the next
  double tickFrames_ = 0;                 ///< output frames left of the tick being played
  double passed_ = 0;                     ///< time passed without a card, not yet a whole frame of sound
  std::vector<Asked> asked_;              ///< in the order asked
  double stamp_ = -1;
  std::array<Voice, 1> voices_{};  ///< (so two effects at most sound at once)
  u32 voicesStarted_ = 0;
  std::mutex mutex_;
  std::vector<float> unheard_;
};

}  // namespace encore
