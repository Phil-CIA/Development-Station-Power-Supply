#pragma once

// Build-time checks for output_control.h. A failing check breaks the firmware build.

#include "output_control.h"

namespace output_ctl {
namespace checks {

constexpr bool rep(const char* p, bool h0, ChState s0, bool h1, ChState s1) {
  Report r = {};
  const bool ok = parseReport(p, r);
  return ok == (h0 || h1) && r.has[0] == h0 && r.has[1] == h1 && (!h0 || r.state[0] == s0) &&
         (!h1 || r.state[1] == s1);
}
constexpr bool err(const char* p, bool h0, ChState s0, bool h1, ChState s1) {
  Report r = {};
  const bool ok = parseErrReport(p, r);
  return ok == (h0 || h1) && r.has[0] == h0 && r.has[1] == h1 && (!h0 || r.state[0] == s0) &&
         (!h1 || r.state[1] == s1);
}
constexpr ChState U = ChState::Unknown;
constexpr ChState F = ChState::Off;
constexpr ChState N = ChState::On;

// GET OUTPUT reply: UNKNOWN stays UNKNOWN, never OFF.
static_assert(rep("OUTPUT CH1=ON CH2=OFF", true, N, true, F), "GET reply");
static_assert(rep("OUTPUT CH1=UNKNOWN CH2=ON", true, U, true, N), "GET reply with UNKNOWN");
static_assert(rep("OUTPUT CH1=ON CH2=OFF junk", false, U, false, U), "trailing text rejected");
static_assert(rep("OUTPUT CH1=MAYBE CH2=OFF", false, U, false, U), "bad token rejected");
// Per-channel ACK/EVT touches only its channel.
static_assert(rep("OUTPUT CH1 ON", true, N, false, U), "CH1 ON");
static_assert(rep("OUTPUT CH2 OFF", false, U, true, F), "CH2 OFF");
static_assert(rep("OUTPUT CH3 ON", false, U, false, U), "no CH3");
static_assert(rep("OUTPUT CH1 ON refused", false, U, false, U), "not a bare report");
// STOP ALL ACK and the legacy aggregate EVT both mean both OFF.
static_assert(rep("STOP ALL", true, F, true, F), "STOP ALL ACK");
static_assert(rep("OUTPUT OFF", true, F, true, F), "legacy OFF event");
static_assert(rep("OUTPUT ON", false, U, false, U), "legacy ON is not a state");
static_assert(rep("ILIM CH1 3000", false, U, false, U), "unrelated");

// ERR: write failures make the channel UNKNOWN; a refused ON changes nothing.
static_assert(err("OUTPUT CH1 ON write fail state=UNKNOWN", true, U, false, U), "CH1 write fail");
static_assert(err("OUTPUT CH2 OFF write fail state=UNKNOWN", false, U, true, U), "CH2 OFF write fail");
static_assert(err("OUTPUT CH1 ON refused fault=TRIP", false, U, false, U), "refused ON");
static_assert(err("STOP ALL write fail CH1=OFF CH2=UNKNOWN", true, F, true, U), "STOP ALL write fail");
static_assert(err("OUTPUT ON unsupported; use OUTPUT CH1|CH2 ON", false, U, false, U), "legacy reject");

// Exact pending-command matching: a GET OUTPUT reply never resolves a command.
static_assert(matchReply(Cmd::ChOn, 0, false, "OUTPUT CH1 ON") == Reply::Ack, "own ACK");
static_assert(matchReply(Cmd::ChOn, 0, false, "OUTPUT CH1=ON CH2=OFF") == Reply::Unrelated, "GET reply");
static_assert(matchReply(Cmd::ChOn, 0, false, "OUTPUT CH2 ON") == Reply::Unrelated, "other channel");
static_assert(matchReply(Cmd::ChOff, 1, false, "OUTPUT CH2 OFF") == Reply::Ack, "CH2 OFF ACK");
static_assert(matchReply(Cmd::StopAll, 0, false, "STOP ALL") == Reply::Ack, "STOP ALL ACK");
static_assert(matchReply(Cmd::StopAll, 0, false, "OUTPUT OFF") == Reply::Unrelated, "EVT text is not the ACK");
static_assert(matchReply(Cmd::ChOn, 0, true, "OUTPUT CH1 ON refused fault=TRIP") == Reply::Err, "refused");
static_assert(matchReply(Cmd::ChOn, 0, true, "OUTPUT CH1 ONX") == Reply::Unrelated, "prefix only");
static_assert(matchReply(Cmd::ChOn, 1, true, "OUTPUT CH1 ON refused fault=TRIP") == Reply::Unrelated, "other ch ERR");
static_assert(matchReply(Cmd::StopAll, 0, true, "STOP ALL write fail CH1=OFF CH2=OFF") == Reply::Err, "stop fail");
static_assert(matchReply(Cmd::ChOn, 0, true, "ILIM CH1 rejected") == Reply::Unrelated, "ILIM ERR");
static_assert(matchReply(Cmd::None, 0, false, "STOP ALL") == Reply::Unrelated, "nothing pending");

// Tap policy: ON only from host-reported OFF; OFF for ON or UNKNOWN; nothing without a live link.
static_assert(channelTapAction(true, false, false, F) == ChTap::OpenOnConfirm, "ON from OFF");
static_assert(channelTapAction(true, false, false, U) == ChTap::RequestOff, "UNKNOWN offers OFF");
static_assert(channelTapAction(true, false, false, N) == ChTap::RequestOff, "OFF from ON");
static_assert(channelTapAction(true, false, true, N) == ChTap::RequestOff, "ILIM write does not block OFF");
static_assert(channelTapAction(true, false, true, F) == ChTap::None, "ILIM write blocks ON");
static_assert(channelTapAction(true, true, false, N) == ChTap::None, "command pending");
static_assert(channelTapAction(false, false, false, F) == ChTap::None, "no live link");
static_assert(!channelOnStillAllowed(true, false, false, U), "ON revoked when state becomes unknown");

constexpr bool summary(ChState a, ChState b, const char* want) {
  char buf[24] = {};
  formatSummary(buf, sizeof(buf), a, b);
  return equals(buf, want);
}
static_assert(summary(N, F, "CH1 ON  CH2 OFF"), "summary");
static_assert(summary(U, U, "CH1 ?  CH2 ?"), "unknown never reads OFF");

}  // namespace checks
}  // namespace output_ctl
