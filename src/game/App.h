#pragma once
// Application shell: owns the window, renderer and audio, and runs either the intro/menu
// screen or a table, both at the original's 60 frames a second.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <future>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "engine/dreams/DreamsSpike.h"
#include "data/GameFiles.h"
#include "game/Art.h"
#include "game/Release.h"
#include "game/Config.h"
#include "game/Online.h"
#include "gfx/Framebuffer.h"
#include "gfx/Palette.h"
#include "gfx/Renderer.h"
#include "engine/game/Front.h"
#include "platform/AudioDevice.h"
#include "platform/Window.h"
#include "core/Keys.h"
#include "core/PadMap.h"
#include "core/Rumble.h"
#include "platform/Gamepad.h"
#include "engine/game/TableGame.h"

union SDL_Event;

namespace encore {

struct AppOptions {
  std::optional<std::filesystem::path> dataDir;
  /// A developer's trial: Pinball Dreams' Ignition laid over the first table, read from this
  /// folder rather than one beside the game's own, and opened at once (engine/dreams).
  std::optional<std::filesystem::path> dreamsSpike;
  /// Which Dreams table --dreams-spike goes straight to: 0 Ignition, 1 Steel Wheel.
  int dreamsTable = 0;
  int table = 0;           ///< open a table directly (1..4), or 0 to start with the intro
  bool fullscreen = false;
  bool skipIntro = false;
  bool squarePixels = false;  ///< show the picture unstretched instead of the original 4:3
  bool smoothEdges = false;   ///< soften the one pixel that straddles two source pixels
  std::optional<Resolution> resolution;  ///< overrides the saved screen mode
  std::optional<bool> crt;               ///< overrides the saved CRT look
  std::optional<bool> hd;                ///< overrides the saved choice of replacement pictures
  std::optional<bool> trail;             ///< overrides the saved choice of the ball's trail
  std::optional<std::filesystem::path> hdDir;  ///< where replacement pictures are read from, instead of the fetched set
  int windowScale = 3;
  bool stats = false;                    ///< log how long each frame takes
  std::optional<std::filesystem::path> screenshot;  ///< render one frame, save it, quit
  std::vector<std::filesystem::path> replays;  ///< recordings to play one after another, as dropped on the program
  /// Film the recordings instead, a clip of each, into this folder (ffmpeg makes the files).
  std::optional<std::filesystem::path> video;
  int videoFrom = 12, videoSeconds = 9;  ///< which seconds of each recording are filmed
  int screenshotFrame = 30;
};

/// The letters the screens before the game are written with. They are the intro's own,
/// kept as a picture beside the application (font.png, from assets/hd, 20 cells of 32 x 14 per
/// row) so that they can be read before any file of the original game is, or even found, and
/// before any HD picture is fetched. The fetched set carries them too, and its copy is preferred.
struct AskFont {
  int width = 0, height = 0;
  Bytes index;              ///< one colour slot per pixel
  std::vector<Rgb> colors;  ///< what each slot looks like; slot 0 fills a letter's cell
};

class App {
 public:
  explicit App(AppOptions options);
  int run();

 private:
  bool init();
  void update(double dt);
  void render();
  bool askToDownload();
  bool askYesNo(std::span<const std::string_view> lines);
  bool askYesNo(std::initializer_list<std::string_view> lines) { return askYesNo(std::span(lines.begin(), lines.size())); }
  void drawWaiting(double seconds, std::string_view line, std::string_view detail = {});
  bool offerArt();
  bool offerRelease();
  void openIntro(int returningFrom);
  void openTable(int index, const encore::Recording* recording = nullptr);
  bool openReplay(const std::filesystem::path& path);
  bool recordingOver();
  void captureFrame(int width, int height);
  void endClip();
  void newGame();
  void saveRecording();
  bool windowEvent(const SDL_Event& e);
  void handleKey(const SDL_Event& e);
  /// A key of the game's, from the keyboard or a controller.
  void applyKey(Key k, bool down);
  /// A controller's buttons, as what they mean on the screen now shown.
  void handlePad(const SDL_Event& e);
  void applyPad(const PadMap::Outputs& outputs);
  PadContext padContext() const;
  /// The frame's size, and how many of its last rows are a table's dot display (0: none).
  void resizeFrame(int width, int height, double pixelAspect, int displayRows = 0, DotMatrix place = DotMatrix::Bottom);
  void setCrt(bool on);
  void loadHdPictures();
  void loadFlipperPictures(int table);
  std::filesystem::path hdPicturePath(const std::string& name) const;
  void setHd(bool on);
  void setBalancedSound(bool on);
  /// ARTWORK and AUDIO as they are now, into the options (which the menu shows) and every driver.
  void showLooks();
  void setBallTrail(bool on);
  void setDotMatrix(DotMatrix place);
  DotMatrix placeDotMatrix();
  void resizeTableFrame();
  void setBoards(const std::array<Rgb, 256>& colours);
  void systemKeys(bool off);
  /// PORTABLE changed in the options: the game's things moved to the program's folder, or back.
  void movePortable(bool on);

  AppOptions options_;
  std::filesystem::path shaderDir_, saveDir_;
  std::filesystem::path artDir_;  ///< the fetched HD pictures in use, or empty for none
  std::future<std::optional<ArtSet>> artCheck_;  ///< the server's current set, being asked for
  std::future<std::optional<ReleaseInfo>> releaseCheck_;  ///< the newest release, being asked for
  GameFiles files_;
  Config config_;
  Window window_;
  Renderer renderer_;
  AudioDevice audio_;
  Gamepads pads_;
  PadMap padMap_;
  bool padText_ = false;  ///< a controller is there and the keyboard has not been used since: prompts name buttons
  RumbleMixer rumble_;
  /// The motors told what the pulses still running come to.
  void shake();
  bool padCursor_ = false;  ///< a controller has been used in the menu: its cursor is shown
  std::optional<std::chrono::steady_clock::time_point> quitHeld_;  ///< Back held in the menu since
  Framebuffer frame_;
  AskFont askFont_;  ///< the letters for the screens shown before the game
  Palette palette_;
  HdFrame hd_;
  std::array<int, 2> panelStrip_{};  ///< the size of the picture repeated down the tall menu's panel, if there is one
  u8 ownFlipperPictures_ = 0;  ///< bit per flipper with a picture of its own
  bool sharedFlipper_ = false;  ///< every flipper drawn from flipper.png (TableScreen::sharedFlipper)
  bool ballTrail_ = true;      ///< the fading ghosts behind the ball
  DotMatrix dotMatrix_ = DotMatrix::Bottom;  ///< where the player wants the dot display
  bool balancedSound_ = true;  ///< this version's mixing rather than the driver's (MusicDriver::setBalanced)
  bool portable_ = false;      ///< the game's things are in the program's folder (Options::portable)
  PortableLock portableLock_ = PortableLock::None;  ///< why PORTABLE cannot be changed now, if it cannot
  bool portableError_ = false; ///< the last change of it failed, which the options are yet to show
  std::unique_ptr<encore::Front> intro_;
  std::unique_ptr<encore::TableGame> table_;
  std::vector<encore::DreamsSpike> dreams_;  ///< Pinball Dreams' tables, where its files are
  int tableIndex_ = 0;  ///< which table is open: 0 to 3, or encore::Front::kIgnition or the next
  std::optional<bool> hdBeforeIgnition_;  ///< the HD pictures' setting, held while Ignition is open
  /// The redrawn pictures are the four tables' own: off for Ignition, and back after it.
  void holdHd(bool ignition);
  bool onDreams() const { return tableIndex_ >= encore::Front::kIgnition; }
  struct Stats {
    double update = 0, draw = 0, wait = 0, worst = 0, seconds = 0;
    int frames = 0;
  } stats_;
  double clock_ = 0;
  double now_ = 0;  ///< when the frames being run were due, in seconds of the steady clock, as of now
  int frameCounter_ = 0;
  Bytes tablePrg_, tableMod_;  ///< the open table's files, for a table of its own per game
  bool recordingSaved_ = false;  ///< the open table's game has been kept
  std::unique_ptr<ScoreSender> sender_;
  // A recording being played: the table's keys come from it until its last frame.
  std::optional<encore::Recording> replay_;
  std::size_t replayNext_ = 0;  ///< its next event
  u32 replayFrame_ = 0;         ///< frames of it played
  bool replaying_ = false;
  bool fromReplay_ = false;     ///< the table is the recording's, until a game of one's own
  std::size_t nextReplay_ = 0;  ///< of AppOptions::replays
  // Filming (AppOptions::video): frames go to ffmpeg as they are drawn, a clip per recording.
  std::FILE* clip_ = nullptr;
  int clips_ = 0, clipWidth_ = 0, clipHeight_ = 0;
  std::vector<u8> clipFrame_;
  bool running_ = true;
  bool sound_ = false;            ///< a sound card is playing the music
};

}  // namespace encore
