// Match trace: a read-only record of a played-back match (who built, lost and saw what, when), in the same
// format as GeneralsReplayLab's traces of human online games, so AI matches can be compared with them.
// Active only while GX_MATCH_TRACE names an output folder; it never changes game state.
#pragma once

class Object;
class Player;
class UpgradeTemplate;
class DamageInfo;

namespace MatchTrace
{
#if RTS_ZEROHOUR
void onReplayStart(const char *replayFile);
void onFrame();
void onReplayEnd();
#else
// Only Zero Hour records traces.
inline void onReplayStart(const char *) {}
inline void onFrame() {}
inline void onReplayEnd() {}
#endif
void onBuilt(const Player *player, const Object *obj, bool structure);
void onUpgrade(const Player *player, const UpgradeTemplate *upgrade);
void onDie(const Object *victim, const DamageInfo *damage);
}
