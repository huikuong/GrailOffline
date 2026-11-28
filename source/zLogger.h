#pragma once

enum { ZONE };
enum ELogLevel { e_Debug, e_Information, e_Warning, e_Error };

template <typename... Args>
void ztLoggerWrite(int, ELogLevel, const char*, Args&&...) {}
