#pragma once

#include "f405_update_engine.h"

namespace f405_update {

enum class Opcode : uint8_t { Status = 1, Begin = 2, Data = 3, Commit = 4, Boot = 5 };
enum class ProtocolStatus : uint8_t {
  Ok = 0, Invalid = 1, Busy = 2, Order = 3, Io = 4, Journal = 5,
  NoSpace = 6, BadImage = 7, Unsafe = 8, Sequence = 9
};

inline ProtocolStatus protocolStatus(UpdateResult result) {
  switch (result) {
    case UpdateResult::Ok: return ProtocolStatus::Ok;
    case UpdateResult::Invalid: return ProtocolStatus::Invalid;
    case UpdateResult::Busy: return ProtocolStatus::Busy;
    case UpdateResult::Order: return ProtocolStatus::Order;
    case UpdateResult::Io: return ProtocolStatus::Io;
    case UpdateResult::Journal: return ProtocolStatus::Journal;
    case UpdateResult::NoSpace: return ProtocolStatus::NoSpace;
    case UpdateResult::BadImage: return ProtocolStatus::BadImage;
    case UpdateResult::NotInstalling: return ProtocolStatus::Invalid;
  }
  return ProtocolStatus::Invalid;
}

template <typename Backend>
class UpdateProtocol {
 public:
  UpdateProtocol(Backend& backend, UpdateEngine<Backend>& engine)
      : backend_(backend), engine_(engine) {}

  // `safe` must be a fresh hardware OFF check, not a cached command state.
  uart4_update::Frame handle(const uart4_update::Frame& request, bool safe, bool& boot) {
    boot = false;
    if (request.payload_size > uart4_update::kMaxPayload) {
      return response(request, ProtocolStatus::Invalid);
    }
    if (have_last_ && request.sequence == last_request_.sequence) {
      if (request.opcode == last_request_.opcode &&
          request.payload_size == last_request_.payload_size &&
          memcmp(request.payload, last_request_.payload, request.payload_size) == 0) {
        return last_response_;
      }
      return response(request, ProtocolStatus::Sequence);
    }

    uart4_update::Frame reply = response(request, ProtocolStatus::Invalid);
    if (request.opcode == static_cast<uint8_t>(Opcode::Status) && request.payload_size == 0) {
      JournalScan scan = {};
      if (scanJournal(backend_, scan) != JournalResult::Ok) {
        reply = response(request, ProtocolStatus::Journal);
      } else {
        reply = response(request, ProtocolStatus::Ok);
        reply.payload_size = 11;
        reply.payload[1] = scan.has_entry ? static_cast<uint8_t>(scan.latest.phase) : 0;
        reply.payload[2] = engine_.activeValid() ? 1 : 0;
        writeLe32(reply.payload + 3, scan.has_entry ? scan.latest.image.image_size : 0);
        writeLe32(reply.payload + 7, scan.has_entry ? scan.latest.image.image_crc32 : 0);
      }
    } else if (!safe) {
      reply = response(request, ProtocolStatus::Unsafe);
    } else if (request.opcode == static_cast<uint8_t>(Opcode::Begin) && request.payload_size == 20) {
      const uint8_t* p = request.payload;
      const ImageHeader header = {
          readLe32(p), readLe32(p + 4), readLe32(p + 8), readLe32(p + 12), readLe32(p + 16)};
      reply = response(request, protocolStatus(engine_.begin(header)));
    } else if (request.opcode == static_cast<uint8_t>(Opcode::Data) && request.payload_size > 4) {
      reply = response(request, protocolStatus(engine_.write(
          readLe32(request.payload), request.payload + 4, request.payload_size - 4)));
    } else if (request.opcode == static_cast<uint8_t>(Opcode::Commit) && request.payload_size == 0) {
      reply = response(request, protocolStatus(engine_.commit()));
    } else if (request.opcode == static_cast<uint8_t>(Opcode::Boot) && request.payload_size == 0) {
      boot = engine_.activeValid();
      reply = response(request, boot ? ProtocolStatus::Ok : ProtocolStatus::BadImage);
    }
    last_request_ = request;
    last_response_ = reply;
    have_last_ = true;
    return reply;
  }

 private:
  static uart4_update::Frame response(const uart4_update::Frame& request, ProtocolStatus status) {
    uart4_update::Frame frame = {};
    frame.sequence = request.sequence;
    frame.opcode = request.opcode | 0x80u;
    frame.payload[0] = static_cast<uint8_t>(status);
    frame.payload_size = 1;
    return frame;
  }

  Backend& backend_;
  UpdateEngine<Backend>& engine_;
  uart4_update::Frame last_request_ = {};
  uart4_update::Frame last_response_ = {};
  bool have_last_ = false;
};

}  // namespace f405_update
