// SetupScreen.h - the screen before the game on iPhone and iPad: copies the game from the PC.
// GeneralsX @feature ClaudeCode 25/12/2026 The same as SetupActivity.java, without choosing a folder: the app's own
// folder is open in the Files app.

#pragma once

#include <functional>
#include <string>

namespace GeneralsX
{
namespace Platform
{
namespace Mobile
{

/// Shows the screen if the game is missing or a scanned code opened the app. Returns when the game can start.
void runSetupScreen(const std::string &documents, const std::function<bool()> &hasGame);

} // namespace Mobile
} // namespace Platform
} // namespace GeneralsX
