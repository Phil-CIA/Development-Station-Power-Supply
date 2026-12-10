#pragma once

// Per-channel output control (#128): host reply parsing, exact pending-command matching and the
// tap policy. Free of Arduino and LVGL and constexpr, so output_control_checks.h verifies it at
// build time (same pattern as ilim_core_checks.h).
//
// Host contract (STM32 F405, PR #140):
//   CMD:OUTPUT CHn ON|OFF -> ACK:OUTPUT CHn ON|OFF + EVT:OUTPUT CHn ON|OFF
//                            ERR:OUTPUT CHn ON refused fault=TRIP|UNREADABLE
//                            ERR:OUTPUT CHn ON|OFF write fail state=UNKNOWN
//   CMD:STOP ALL          -> ACK:STOP ALL + EVT:OUTPUT OFF
//                            ERR:STOP ALL write fail CH1=<s> CH2=<s>
//   CMD:GET OUTPUT        -> ACK:OUTPUT CH1=<s> CH2=<s>   (<s> = ON|OFF|UNKNOWN)
// An ACK is the commanded state, never a measured rail.

#include <stddef.h>
#include <stdint.h>

namespace output_ctl {

enum class ChState : uint8_t { Unknown, Off, On };

struct Report {
  bool has[2];
  ChState state[2];
};

constexpr size_t textLen(const char* s) {
  size_t n = 0;
  while (s[n] != '\0') ++n;
  return n;
}

constexpr bool startsWith(const char* s, const char* prefix) {
  for (size_t i = 0; prefix[i] != '\0'; ++i) {
    if (s[i] != prefix[i]) return false;
  }
  return true;
}

constexpr bool equals(const char* a, const char* b) {
  return startsWith(a, b) && a[textLen(b)] == '\0';
}

// One ON|OFF|UNKNOWN token that ends at a space or NUL; returns its length, 0 when not a token.
constexpr size_t parseToken(const char* s, ChState& out) {
  const char* const names[3] = {"UNKNOWN", "OFF", "ON"};
  const ChState states[3] = {ChState::Unknown, ChState::Off, ChState::On};
  for (int k = 0; k < 3; ++k) {
    const size_t n = textLen(names[k]);
    if (startsWith(s, names[k]) && (s[n] == ' ' || s[n] == '\0')) {
      out = states[k];
      return n;
    }
  }
  return 0;
}

// Exactly "CH1=<s> CH2=<s>" to the end of the text.
constexpr bool parsePair(const char* s, Report& r) {
  if (!startsWith(s, "CH1=")) return false;
  s += 4;
  ChState a = ChState::Unknown;
  const size_t na = parseToken(s, a);
  if (na == 0) return false;
  s += na;
  if (!startsWith(s, " CH2=")) return false;
  s += 5;
  ChState b = ChState::Unknown;
  const size_t nb = parseToken(s, b);
  if (nb == 0 || s[nb] != '\0') return false;
  r.has[0] = r.has[1] = true;
  r.state[0] = a;
  r.state[1] = b;
  return true;
}

constexpr int channelOf(const char* s) {  // s points at "CHn ..."
  return (startsWith(s, "CH") && (s[2] == '1' || s[2] == '2') && s[3] == ' ') ? s[2] - '1' : -1;
}

// ACK/EVT payloads that carry channel state. Anything else returns false and reports nothing.
constexpr bool parseReport(const char* p, Report& r) {
  r = Report{};
  if (p == nullptr) return false;
  if (equals(p, "OUTPUT OFF") || equals(p, "STOP ALL")) {
    r.has[0] = r.has[1] = true;
    r.state[0] = r.state[1] = ChState::Off;
    return true;
  }
  if (!startsWith(p, "OUTPUT ")) return false;
  const char* s = p + 7;
  if (parsePair(s, r)) return true;
  r = Report{};
  const int ch = channelOf(s);
  if (ch < 0) return false;
  ChState st = ChState::Unknown;
  const size_t n = parseToken(s + 4, st);
  if (n == 0 || s[4 + n] != '\0' || st == ChState::Unknown) return false;
  r.has[ch] = true;
  r.state[ch] = st;
  return true;
}

// ERR payloads that still tell us something about channel state. A refused ON changed nothing.
constexpr bool parseErrReport(const char* p, Report& r) {
  r = Report{};
  if (p == nullptr) return false;
  if (startsWith(p, "STOP ALL write fail ")) return parsePair(p + 20, r);
  if (!startsWith(p, "OUTPUT ")) return false;
  const int ch = channelOf(p + 7);
  if (ch < 0) return false;
  const char* s = p + 11;  // after "OUTPUT CHn "
  ChState cmd = ChState::Unknown;
  const size_t n = parseToken(s, cmd);
  if (n == 0 || cmd == ChState::Unknown) return false;
  if (!startsWith(s + n, " write fail")) return false;
  r.has[ch] = true;
  r.state[ch] = ChState::Unknown;
  return true;
}

// ── Pending command ─────────────────────────────────────────────────────────
enum class Cmd : uint8_t { None, StopAll, ChOn, ChOff };

constexpr const char* commandText(Cmd c, uint8_t ch) {
  return c == Cmd::StopAll                  ? "STOP ALL"
         : (c == Cmd::ChOn && ch == 0u)     ? "OUTPUT CH1 ON"
         : (c == Cmd::ChOn && ch == 1u)     ? "OUTPUT CH2 ON"
         : (c == Cmd::ChOff && ch == 0u)    ? "OUTPUT CH1 OFF"
         : (c == Cmd::ChOff && ch == 1u)    ? "OUTPUT CH2 OFF"
                                            : nullptr;
}

enum class Reply : uint8_t { Unrelated, Ack, Err };

// Only the command's own reply resolves it: a GET OUTPUT reply ("OUTPUT CH1=..") or another
// channel's ACK never does. ERR matches the command text followed by a space or the end.
constexpr Reply matchReply(Cmd c, uint8_t ch, bool is_err, const char* p) {
  const char* expect = commandText(c, ch);
  if (expect == nullptr || p == nullptr) return Reply::Unrelated;
  if (!is_err) return equals(p, expect) ? Reply::Ack : Reply::Unrelated;
  const size_t n = textLen(expect);
  return (startsWith(p, expect) && (p[n] == ' ' || p[n] == '\0')) ? Reply::Err : Reply::Unrelated;
}

// ── Tap policy ──────────────────────────────────────────────────────────────
enum class ChTap : uint8_t { None, RequestOff, OpenOnConfirm };

// OFF is one tap for a channel that is ON or UNKNOWN; ON only from a host-reported OFF, through a
// confirmation, and never while an ILIM write is unresolved. Nothing while a command is in flight.
constexpr ChTap channelTapAction(bool link_live, bool cmd_pending, bool limit_busy, ChState s) {
  return (!link_live || cmd_pending) ? ChTap::None
         : (s != ChState::Off)       ? ChTap::RequestOff
         : limit_busy                ? ChTap::None
                                     : ChTap::OpenOnConfirm;
}

// Re-checked while the ON dialog is open and again when it is confirmed.
constexpr bool channelOnStillAllowed(bool link_live, bool cmd_pending, bool limit_busy, ChState s) {
  return channelTapAction(link_live, cmd_pending, limit_busy, s) == ChTap::OpenOnConfirm;
}

constexpr const char* stateName(ChState s) {
  return s == ChState::On ? "ON" : s == ChState::Off ? "OFF" : "?";
}

// "CH1 ON  CH2 ?" for the STOP ALL button; UNKNOWN is never shown as OFF.
constexpr void formatSummary(char* buf, size_t len, ChState ch1, ChState ch2) {
  if (len == 0) return;
  const char* parts[4] = {"CH1 ", stateName(ch1), "  CH2 ", stateName(ch2)};
  size_t n = 0;
  for (int k = 0; k < 4; ++k) {
    for (size_t i = 0; parts[k][i] != '\0' && n + 1 < len; ++i) buf[n++] = parts[k][i];
  }
  buf[n] = '\0';
}

}  // namespace output_ctl
