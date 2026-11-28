#include "GameGrail.h"
#include "offline_bridge.h"

#include <stdexcept>
#include <string>

void GameGrail::sendMessage(int id, uint16_t type, google::protobuf::Message& message) {
    offline->publish(*this, id, type, message);
}

void GameGrail::sendMessageExcept(int id, uint16_t type, google::protobuf::Message& message) {
    for (int seat = 0; seat < m_maxPlayers; ++seat) {
        if (seat != id) offline->publish(*this, seat, type, message);
    }
}

void GameGrail::observeCardChange(int seat, int area, int direction, int otherArea, int amount, int cause) {
    if (offline) offline->observeCardChange(*this, seat, area, direction, otherArea, amount, cause);
}

void GameGrail::observeDamage(int target, const HARM& harm) {
    if (harm.point > 0 && (harm.type == HARM_ATTACK || harm.type == HARM_MAGIC) &&
        harm.srcID >= 0 && harm.srcID < getGameMaxPlayers() &&
        getPlayerEntity(harm.srcID)->getColor() != getPlayerEntity(target)->getColor())
        performance[harm.srcID].damage += harm.point;
    if (offline) offline->observeDamage(*this, harm.srcID, target, harm.type, harm.point);
}

bool GameGrail::waitForOne(int id, uint16_t type, google::protobuf::Message& request, int) {
    auto reply = offline->respond(*this, id, type, request);
    m_ready[id] = static_cast<bool>(reply);
    getPlayerContext(id)->setBuf(reply.release());
    return m_ready[id];
}

bool GameGrail::waitForAll(uint16_t type, void** requests, int timeout) {
    bool ready = true;
    for (int seat = 0; seat < m_maxPlayers; ++seat) {
        auto& request = *static_cast<google::protobuf::Message*>(requests[seat]);
        if (!waitForOne(seat, type, request, timeout)) ready = false;
    }
    return ready;
}

bool GameGrail::waitForAllConnected(uint16_t type, google::protobuf::Message& request, int timeout) {
    bool ready = true;
    for (int seat = 0; seat < m_maxPlayers; ++seat) {
        if (getPlayerContext(seat)->isConnected() && !waitForOne(seat, type, request, timeout))
            ready = false;
    }
    return ready;
}

void GameGrail::onOfflineFinished() {
    dying = true;
}

int GameGrail::resolveTopState() {
    auto* current=topGameState();
    if (roleInited) offline->observeState(*this,current->state);
    // Reactions can pop their own state. Keep it alive until its handler returns.
    executingState=current;
    const int result=current->handle(this);
    executingState=nullptr;
    finishedState.reset();
    auto reactions=std::move(afterHandler);
    afterHandler.clear();
    for(auto it=reactions.rbegin();it!=reactions.rend();++it)(*it)();
    return result;
}

void GameGrail::GameRun() {
    std::string stateName;
    for (int iteration = 0; !dying && iteration < 50000; ++iteration) {
        auto* state = topGameState();
        stateName = state->type();
        const int result = resolveTopState();
        if (result != GE_SUCCESS && result != GE_TIMEOUT && result != GE_URGENT) {
            throw std::runtime_error(
                "Rules engine rejected an operation in " + stateName + " (" + std::to_string(result) + ")");
        }
    }
    if (!gameover) throw std::runtime_error(
        "Match stopped in " + stateName + ", round " + std::to_string(m_roundId)
        + ", seat " + std::to_string(m_currentPlayerID));
    dead = true;
}
