#pragma once

#include <cstdint>
#include <memory>

namespace google { namespace protobuf { class Message; } }
class GameGrail;

class OfflineBridge {
public:
    using Message = google::protobuf::Message;

    virtual ~OfflineBridge() = default;
    virtual std::unique_ptr<Message> respond(
        GameGrail& game, int seat, std::uint16_t type, const Message& request) = 0;
    virtual void publish(GameGrail& game, int seat, std::uint16_t type, const Message& message) = 0;
    virtual void observeState(GameGrail&, int) {}
    virtual void observeCardChange(GameGrail&, int, int, int, int, int, int) {}
    virtual void observeDamage(GameGrail&, int, int, int, int) {}
};
