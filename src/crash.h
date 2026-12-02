#pragma once
// Windows: logs unhandled exceptions with a stack. Elsewhere (Android): signals write the crash file (SetCrashFile),
// which the next start reads and shows.
#include <string>

void InstallCrashHandler();
void SetCrashFile(const std::string& path);
// What the app is doing now ("game", "crt draw"...): a static string, kept for the crash file.
void CrashStage(const char* stage);
// A line the crash file carries (the renderer in use).
void CrashNote(const char* note);

// Sets the stage for a scope, then puts the previous one back.
struct CrashScope {
  explicit CrashScope(const char* stage);
  ~CrashScope();
  const char* was;
};
