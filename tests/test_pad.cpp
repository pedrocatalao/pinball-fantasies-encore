#include "Test.h"
#include "core/PadMap.h"
#include "core/Rumble.h"

using namespace encore;

namespace {
PadOutput down(Key k) { return {PadOutput::Kind::KeyDown, k}; }
PadOutput up(Key k) { return {PadOutput::Kind::KeyUp, k}; }
PadOutput command(PadCommand c) { return {PadOutput::Kind::Command, Key::None, c}; }
using Outputs = PadMap::Outputs;
PadMap on(PadContext c, PadLayout layout = PadLayout::Shoulders) {
  PadMap pad;
  pad.layout = layout;
  pad.setContext(c);
  return pad;
}
}  // namespace

TEST(pad_a_flipper_stays_up_while_either_of_its_buttons_holds_it) {
  PadMap pad = on(PadContext::Table);
  CHECK(pad.press(PadButton::L1) == Outputs{down(Key::ShiftLeft)});
  CHECK(pad.press(PadButton::L2) == Outputs{});
  CHECK(pad.release(PadButton::L1) == Outputs{});
  CHECK(pad.release(PadButton::L2) == Outputs{up(Key::ShiftLeft)});
}

TEST(pad_what_is_held_is_let_go_when_the_screen_changes_and_only_once) {
  PadMap pad = on(PadContext::Table);
  pad.press(PadButton::R1);
  pad.press(PadButton::A);
  CHECK(pad.setContext(PadContext::Paused) == (Outputs{up(Key::ArrowDown), up(Key::ShiftRight)}));
  CHECK(pad.release(PadButton::A) == Outputs{});
  CHECK(pad.release(PadButton::R1) == Outputs{});
  CHECK(pad.press(PadButton::A) == Outputs{down(Key::R)});
}

TEST(pad_start_starts_a_game_and_then_pauses_it) {
  PadMap pad = on(PadContext::Table);
  CHECK(pad.press(PadButton::Start) == Outputs{down(Key::Enter)});
  CHECK(pad.press(PadButton::Y) == Outputs{});
  pad.playing = true;  // (with Start still held: it lets go of what it pressed)
  CHECK(pad.release(PadButton::Start) == Outputs{up(Key::Enter)});
  CHECK(pad.press(PadButton::Start) == Outputs{down(Key::P)});
  CHECK(pad.press(PadButton::Y) == Outputs{down(Key::Enter)});
}

TEST(pad_the_classic_layout_has_the_left_flipper_on_the_directions) {
  PadMap pad = on(PadContext::Table, PadLayout::Classic);
  CHECK(pad.press(PadButton::Right) == Outputs{down(Key::ShiftLeft)});
  CHECK(pad.press(PadButton::A) == Outputs{down(Key::ShiftRight)});
  CHECK(pad.press(PadButton::X) == Outputs{down(Key::ArrowDown)});
  CHECK(pad.press(PadButton::B) == Outputs{down(Key::Space)});
}

TEST(pad_questions_are_yes_on_a_and_no_on_b) {
  PadMap pad = on(PadContext::Question);
  CHECK(pad.press(PadButton::A) == Outputs{down(Key::Y)});
  CHECK(pad.press(PadButton::B) == Outputs{down(Key::N)});
}

TEST(pad_initials_are_chosen_letter_by_letter_round_through_a_space) {
  PadMap pad = on(PadContext::Name);
  CHECK(pad.letter() == 'A');
  CHECK(pad.press(PadButton::Left) == Outputs{command(PadCommand::Letter)});
  CHECK(pad.letter() == ' ');
  pad.release(PadButton::Left);
  pad.press(PadButton::Left);
  CHECK(pad.letter() == 'Z');
  CHECK(pad.press(PadButton::A) == Outputs{down(Key::Z)});
  CHECK(pad.release(PadButton::A) == Outputs{up(Key::Z)});
  CHECK(pad.press(PadButton::B) == Outputs{});
}

TEST(pad_the_menu_has_a_cursor_and_back_quits_only_when_held) {
  PadMap pad = on(PadContext::Menu);
  CHECK(pad.press(PadButton::Right) == Outputs{command(PadCommand::CursorNext)});
  CHECK(pad.press(PadButton::A) == Outputs{command(PadCommand::Launch)});
  CHECK(pad.press(PadButton::Back) == Outputs{command(PadCommand::QuitHeld)});
  CHECK(pad.release(PadButton::Back) == Outputs{command(PadCommand::QuitReleased)});
}

TEST(pad_back_held_quits_from_a_page_too_and_through_a_change_of_page) {
  PadMap pad = on(PadContext::MenuPage);
  CHECK(pad.press(PadButton::Back) == Outputs{command(PadCommand::QuitHeld)});
  CHECK(pad.setContext(PadContext::Menu) == Outputs{});
  CHECK(pad.release(PadButton::Back) == Outputs{command(PadCommand::QuitReleased)});
  pad.press(PadButton::Back);
  CHECK(pad.setContext(PadContext::Table) == Outputs{command(PadCommand::QuitReleased)});
}

TEST(pad_names_fit_where_the_game_says_y_or_n) {
  for (const PadStyle style : {PadStyle::Xbox, PadStyle::PlayStation, PadStyle::Nintendo})
    CHECK(padNames(style).south.size() == 1 && padNames(style).east.size() == 1);
}

TEST(pad_a_trigger_is_pressed_past_one_point_and_let_go_short_of_another) {
  PadAxis trigger{12000, 8000};
  CHECK(!trigger.set(11000));
  CHECK(trigger.set(13000));
  CHECK(!trigger.set(9000));
  CHECK(trigger.set(7000));
  CHECK(!trigger.down());
}

TEST(rumble_each_kind_can_be_turned_off) {
  Feel all;
  all.bumper = all.sling = all.flipper = all.nudge = all.tilt = all.drain = true;
  all.launch = 32;
  Options o;
  o.rumbleBumpers = o.rumbleFlippers = o.rumbleLaunch = o.rumbleNudge = false;
  RumbleMixer mixer;
  mixer.add(all, o, 1000);
  CHECK(!mixer.update(1000));
  o.rumbleFlippers = true;
  mixer.add(all, o, 1000);
  const auto motors = mixer.update(1000);
  CHECK(motors && motors->ms == 150 && motors->low > 0);
}

TEST(rumble_off_is_silent_and_light_is_weaker) {
  Feel bumper;
  bumper.bumper = true;
  Options o;
  o.rumble = RumbleStrength::Off;
  RumbleMixer off;
  off.add(bumper, o, 0);
  CHECK(!off.update(0));
  o.rumble = RumbleStrength::Light;
  RumbleMixer light;
  light.add(bumper, o, 0);
  o.rumble = RumbleStrength::Strong;
  RumbleMixer strong;
  strong.add(bumper, o, 0);
  const auto a = light.update(0), b = strong.update(0);
  CHECK(a && b && a->low < b->low && a->low >= 0.3 * 0xffff - 1);
}

TEST(rumble_a_weak_pulse_does_not_cut_off_a_strong_one) {
  Options o;
  o.rumble = RumbleStrength::Strong;
  Feel launch, flipper;
  launch.launch = 32;
  flipper.flipper = true;
  RumbleMixer mixer;
  mixer.add(launch, o, 0);
  const auto first = mixer.update(0);
  mixer.add(flipper, o, 10);
  CHECK(!mixer.update(10));  // (nothing new to tell the controller)
  const auto after = mixer.update(250);
  CHECK(first && after && after->low == 0 && after->ms == 0);
}
