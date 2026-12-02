// Stand-ins for the Windows-only parts (steam.cpp, external.cpp) on other platforms (Android, Linux).
#include "external.h"
#include "steam.h"

namespace steam {

std::string AddToSteam() { return "WINDOWS ONLY"; }

}  // namespace steam

namespace external {

bool Run(SDL_Window*, const std::filesystem::path& exe, const std::vector<std::string>&, std::string* error,
         int* exit_code) {
  if (error) *error = "can't start " + exe.filename().string() + " here (Windows only so far)";
  if (exit_code) *exit_code = -1;
  return false;
}

}  // namespace external
