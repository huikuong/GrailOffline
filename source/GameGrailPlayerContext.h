#pragma once

#include "PlayerContext.h"
#include <memory>
#include <google/protobuf/message.h>

class GameGrailPlayerContext : public PlayerContext
{
public:
	GameGrailPlayerContext() : ready(false) {}
	void setBuf(void* reply) { buf.reset(static_cast<google::protobuf::Message*>(reply)); }
	void* getBuf() { return buf.get(); }
	void setReady(bool r) { ready = r; }
	bool isReady() { return ready; }
	void setName(std::string n) { name = n; }
	std::string getName() { return name; }
private:
	bool ready;
	std::string name;
	std::unique_ptr<google::protobuf::Message> buf;
};
