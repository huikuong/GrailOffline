#pragma once

// The legacy role files still declare their network dispatch callbacks.
// The standalone match sends replies through OfflineBridge.
class UserTask {
public:
    bool tryNotify(int, int, int, void*) { return false; }
};
