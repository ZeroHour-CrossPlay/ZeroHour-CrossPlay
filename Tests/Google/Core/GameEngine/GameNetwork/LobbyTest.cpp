/* SPDX-License-Identifier: GPL-3.0-or-later */
// What the lobby sends to other players and remembers for the next game.
#include <gtest/gtest.h>
#include <memory>
#include <string>

#include "../Common/FileSystemTestFixture.h"
#include "Common/AIRules.h"
#include "Common/GameState.h"
#include "Common/GlobalData.h"
#include "Common/MultiplayerSave.h"
#include "Common/MultiplayerSettings.h"
#include "Common/PlayerTemplate.h"
#include "Common/Recorder.h"
#include "GameClient/GameText.h"
#include "GameClient/MapUtil.h"
#include "GameNetwork/GameInfo.h"

#if defined(SAGE_USE_NGMP)
#include "GameNetwork/GeneralsOnline/HostedSlots.h"
#include "GameNetwork/GeneralsOnline/LobbyUpdates.h"
#include "GameNetwork/GeneralsOnline/PostedSlotStates.h"
#endif

namespace
{
// Creates a part of the game for one test, unless it is there already.
template <typename Base>
class Provided
{
public:
	template <typename Create>
	Provided(Base *&global, Create create) : m_global(global)
	{
		if (!m_global)
		{
			m_owned = create();
			m_global = m_owned;
		}
	}
	~Provided()
	{
		if (m_owned)
		{
			m_global = nullptr;
			delete m_owned;
		}
	}

private:
	Base *&m_global;
	Base *m_owned = nullptr;
};

struct Lobby
{
	Lobby()
	{
		for (Int i = 0; i < MAX_SLOTS; ++i)
			game.setSlotPointer(i, &slots[i]);
		game.reset();
		for (GameSlot &slot : slots)
			slot.setState(SLOT_OPEN);
	}

	GameSlot slots[MAX_SLOTS];
	GameInfo game;
};

class LobbyTest : public FileSystemTestFixture
{
protected:
	void SetUp() override
	{
		FileSystemTestFixture::SetUp();
		if (!TheWritableGlobalData)
			TheWritableGlobalData = new GlobalData;		// Other tests keep it as well.
		m_text = std::make_unique<Provided<GameTextInterface>>(TheGameText, CreateGameTextInterface);
		m_state = std::make_unique<Provided<GameState>>(TheGameState, [] { return new GameState; });
		m_maps = std::make_unique<Provided<MapCache>>(TheMapCache, [] { return new MapCache; });
		m_armies = std::make_unique<Provided<PlayerTemplateStore>>(ThePlayerTemplateStore, [] { return new PlayerTemplateStore; });
		m_settings = std::make_unique<Provided<MultiplayerSettings>>(TheMultiplayerSettings, [] { return new MultiplayerSettings; });
	}

	void TearDown() override
	{
		m_settings.reset();
		m_armies.reset();
		m_maps.reset();
		m_state.reset();
		m_text.reset();
		FileSystemTestFixture::TearDown();
	}

	static AsciiString mapPath()
	{
		AsciiString path = TheMapCache->getMapDir();
		path.concat("\\Test Map\\Test Map.map");
		return path;
	}

private:
	std::unique_ptr<Provided<GameTextInterface>> m_text;
	std::unique_ptr<Provided<GameState>> m_state;
	std::unique_ptr<Provided<MapCache>> m_maps;
	std::unique_ptr<Provided<PlayerTemplateStore>> m_armies;
	std::unique_ptr<Provided<MultiplayerSettings>> m_settings;
};
} // namespace

TEST_F(LobbyTest, NoRushOnlyAcceptsTheOfferedMinutes)
{
	Lobby lobby;
	for (Int minutes : { 0, 5, 10, 15, 20 })
	{
		lobby.game.setNoRushMinutes(minutes);
		EXPECT_EQ(lobby.game.getNoRushMinutes(), minutes);
	}
	for (Int minutes : { -5, 7, 25 })
	{
		lobby.game.setNoRushMinutes(minutes);
		EXPECT_EQ(lobby.game.getNoRushMinutes(), 0) << minutes;
	}
}

TEST_F(LobbyTest, AStartSpotThatTheMapLacksBecomesRandom)
{
	Lobby lobby;
	const Int spots[] = { 2, 1, 1, -1 };
	for (Int i = 0; i < 4; ++i)
	{
		lobby.slots[i].setState(SLOT_MAVERICK_AI);
		lobby.slots[i].setStartPos(spots[i]);
	}

	lobby.game.resetImpossibleStartSpots(2);

	EXPECT_EQ(lobby.slots[0].getStartPos(), -1) << "missing on a map for two";
	EXPECT_EQ(lobby.slots[1].getStartPos(), 1);
	EXPECT_EQ(lobby.slots[2].getStartPos(), -1) << "taken";
	EXPECT_EQ(lobby.slots[3].getStartPos(), -1);
}

TEST_F(LobbyTest, ASmallerMapRemovesTheLastAIsButNoHumans)
{
	const SlotState players[] = { SLOT_PLAYER, SLOT_RUSH_AI, SLOT_PLAYER, SLOT_MAVERICK_AI, SLOT_PLAYER, SLOT_BRUTAL_AI };
	const auto remaining = [&players](Int numPlayers) {
		Lobby lobby;
		for (Int i = 0; i < 6; ++i)
			lobby.slots[i].setState(players[i]);
		lobby.slots[4].setPlayerTemplate(PLAYERTEMPLATE_OBSERVER);	// Needs no room on the map.
		lobby.game.removeSurplusAIs(numPlayers);

		std::string slots;
		for (Int i = 0; i < 6; ++i)
			slots += lobby.slots[i].isHuman() ? 'H' : lobby.slots[i].isAI() ? 'A' : '-';
		return slots;
	};

	EXPECT_EQ(remaining(8), "HAHAHA");
	EXPECT_EQ(remaining(5), "HAHAHA");
	EXPECT_EQ(remaining(4), "HAHAH-");
	EXPECT_EQ(remaining(3), "HAH-H-");
	EXPECT_EQ(remaining(2), "H-H-H-");
	EXPECT_EQ(remaining(1), "H-H-H-");
}

TEST_F(LobbyTest, OtherPlayersGetNoRushAndTheAIPlayers)
{
	Lobby host;
	host.game.setMap(mapPath());
	host.game.setNoRushMinutes(15);
	host.slots[0].setState(SLOT_PLAYER, UnicodeString(L"Anna"), 0x7f000001);
	host.slots[1].setState(SLOT_RUSH_AI);
	host.slots[1].setAICheats(FALSE);
	host.slots[1].setTeamNumber(1);
	host.slots[2].setState(SLOT_MAVERICK_AI);
	host.slots[2].setTeamNumber(0);
	host.slots[3].setState(SLOT_BRUTAL_AI);
	host.slots[4].setState(SLOT_CLOSED);

	Lobby guest;
	ASSERT_TRUE(ParseAsciiStringToGameInfo(&guest.game, GameInfoToAsciiString(&host.game)));
	EXPECT_EQ(guest.game.getNoRushMinutes(), 15);
	EXPECT_TRUE(guest.slots[0].isHuman());
	EXPECT_STREQ(guest.slots[0].getName().str(), L"Anna");
	EXPECT_EQ(guest.slots[1].getState(), SLOT_RUSH_AI);
	EXPECT_FALSE(guest.slots[1].hasAICheats());
	EXPECT_EQ(guest.slots[1].getTeamNumber(), 1);
	EXPECT_EQ(guest.slots[2].getState(), SLOT_MAVERICK_AI);
	EXPECT_TRUE(guest.slots[2].hasAICheats());
	EXPECT_EQ(guest.slots[2].getTeamNumber(), 0);
	EXPECT_EQ(guest.slots[3].getState(), SLOT_BRUTAL_AI);
	EXPECT_EQ(guest.slots[4].getState(), SLOT_CLOSED);
	EXPECT_EQ(guest.slots[5].getState(), SLOT_OPEN);
}

TEST_F(LobbyTest, OnlyTheNewAIsCanPlayWithoutCheats)
{
	GameSlot slot;
	slot.setState(SLOT_BRUTAL_AI);
	slot.setAICheats(FALSE);
	EXPECT_TRUE(slot.hasAICheats());
	slot.setState(SLOT_RUSH_AI);
	slot.setAICheats(FALSE);
	EXPECT_FALSE(slot.hasAICheats());
	slot.setState(SLOT_EASY_AI);
	EXPECT_TRUE(slot.hasAICheats());

	for (Bool cheats : { FALSE, TRUE })
	{
		const LobbyPlayerChoice choice = LobbyPlayerChoice::fromItemData(LobbyPlayerChoice{ SLOT_MAVERICK_AI, cheats }.itemData());
		EXPECT_EQ(choice.state, SLOT_MAVERICK_AI);
		EXPECT_EQ(choice.aiCheats, cheats);
	}
}

namespace
{
class SavedMatchTest : public LobbyTest
{
protected:
	void SetUp() override
	{
		LobbyTest::SetUp();
		auto info = std::make_shared<MultiplayerSaveInfo>();
		setSavedSlot(info->slots[0], SLOT_PLAYER, L"Anna", 3, 0);
		setSavedSlot(info->slots[1], SLOT_RUSH_AI, L"", 4, 1);
		info->slots[1].aiCheats = FALSE;
		setSavedSlot(info->slots[2], SLOT_PLAYER, L"Ben", 5, 0);
		setSavedSlot(info->slots[3], SLOT_MAVERICK_AI, L"", 6, 1);

		m_save = TheGameState->getFilePathInSaveDirectory("match.sav");
		m_save.toLower();
		(*TheMapCache)[m_save].m_savedMatch = info;
		m_lobby = std::make_unique<Lobby>();
		m_lobby->game.setMap(m_save);
	}

	void TearDown() override
	{
		m_lobby.reset();
		LobbyTest::TearDown();
	}

	static void setSavedSlot(MultiplayerSaveInfo::Slot &slot, SlotState state, const WideChar *name, Int army, Int team)
	{
		slot.state = state;
		slot.name = name;
		slot.isConnected = state == SLOT_PLAYER;
		slot.playerTemplate = army;
		slot.color = army;
		slot.teamNumber = team;
	}

	static void expectSlot(const GameSlot &slot, SlotState state, Int army, Int team)
	{
		EXPECT_EQ(slot.getState(), state);
		EXPECT_EQ(slot.getPlayerTemplate(), army);
		EXPECT_EQ(slot.getColor(), army);
		EXPECT_EQ(slot.getTeamNumber(), team);
	}

	AsciiString m_save;
	std::unique_ptr<Lobby> m_lobby;		// Needs what SetUp creates.
	GameSlot m_shown[MAX_SLOTS];
};
} // namespace

TEST_F(SavedMatchTest, LobbyShowsTheSavedPlayersAndAIs)
{
	m_lobby->slots[0].setState(SLOT_PLAYER, UnicodeString(L"Ben"));
	m_lobby->slots[1].setState(SLOT_PLAYER, UnicodeString(L"Anna"));

	ASSERT_TRUE(MultiplayerSave::getDisplayedSlots(m_lobby->game, m_shown));
	expectSlot(m_shown[0], SLOT_PLAYER, 5, 0);
	expectSlot(m_shown[1], SLOT_PLAYER, 3, 0);
	expectSlot(m_shown[2], SLOT_RUSH_AI, 4, 1);
	EXPECT_FALSE(m_shown[2].hasAICheats());
	expectSlot(m_shown[3], SLOT_MAVERICK_AI, 6, 1);
	EXPECT_TRUE(m_shown[3].hasAICheats());
	EXPECT_EQ(m_shown[4].getState(), SLOT_OPEN);
}

TEST_F(SavedMatchTest, LobbyKeepsAPlaceForAMissingPlayer)
{
	m_lobby->slots[0].setState(SLOT_PLAYER, UnicodeString(L"Anna"));

	ASSERT_TRUE(MultiplayerSave::getDisplayedSlots(m_lobby->game, m_shown));
	expectSlot(m_shown[0], SLOT_PLAYER, 3, 0);
	EXPECT_EQ(m_shown[1].getState(), SLOT_OPEN);
	expectSlot(m_shown[2], SLOT_RUSH_AI, 4, 1);
	expectSlot(m_shown[3], SLOT_MAVERICK_AI, 6, 1);
}

TEST_F(SavedMatchTest, APlayerWithANewNameGetsTheFreePlace)
{
	m_lobby->slots[0].setState(SLOT_PLAYER, UnicodeString(L"Anna"));
	m_lobby->slots[1].setState(SLOT_PLAYER, UnicodeString(L"Ben2"));

	ASSERT_TRUE(MultiplayerSave::getDisplayedSlots(m_lobby->game, m_shown));
	expectSlot(m_shown[1], SLOT_PLAYER, 5, 0);
}

TEST_F(SavedMatchTest, ANormalMapShowsNothingFromASave)
{
	m_lobby->game.setMap(mapPath());
	EXPECT_FALSE(MultiplayerSave::hasSelectedSave(m_lobby->game));
	EXPECT_FALSE(MultiplayerSave::getDisplayedSlots(m_lobby->game, m_shown));
}

TEST(AIRules, ReleasedNumbersStayTheSame)
{
	// Replays and saves store these numbers. A new rule goes to the end of the list.
	EXPECT_EQ(AI_RULES_TEAM_STRATEGY, 165);
	EXPECT_EQ(AI_RULES_HIJACK_TARGET_VALUE, 220);
	EXPECT_EQ(AI_RULES_RESPECT_NO_RUSH, 281);
	EXPECT_EQ(AI_RULES_SHIELDED_RAPTORS, 304);		// 1.6.25
	EXPECT_EQ(AI_RULES_FIELD_REPAIRS, 332);			// 1.6.26
	EXPECT_EQ(AI_RULES_ORDER_ONLY_UNITS, 333);		// 1.6.27
	EXPECT_GE(AI_RULES_CURRENT, AI_RULES_ORDER_ONLY_UNITS);
}

TEST(AIRules, OnlyOurOwnReplayTagsCount)
{
	const auto rules = [](const char *header) {
		AsciiString options(header);
		const Int number = RecorderClass::takeAIRules(options);
		EXPECT_STREQ("US=1;M=00maps/a;SD=1;S=X:;", options.str()) << header;
		return number;
	};
	EXPECT_EQ(333, rules("TW=333;US=1;M=00maps/a;SD=1;S=X:;"));
	EXPECT_EQ(333, rules("TW=333;TWV=1.6.28;US=1;M=00maps/a;SD=1;S=X:;"));
	EXPECT_EQ(281, rules("GX=281;US=1;M=00maps/a;SD=1;S=X:;"));
	EXPECT_EQ(AI_RULES_RETAIL, rules("GX=400;US=1;M=00maps/a;SD=1;S=X:;"));
	EXPECT_EQ(AI_RULES_RETAIL, rules("AI=7;US=1;M=00maps/a;SD=1;S=X:;"));
}

#if defined(SAGE_USE_NGMP)
TEST(OnlineLobby, KickRemovesThePlayerBeforeTheSlotChanges)
{
	const auto updates = LobbyUpdates::kickPlayer(1234567890123, 3, SLOT_RUSH_AI);
	ASSERT_EQ(updates.size(), 2u);
	EXPECT_EQ(updates[0], nlohmann::json({ { "field", 11 }, { "userid", 1234567890123 } }));
	EXPECT_EQ(updates[1], nlohmann::json({ { "field", 12 }, { "slot_index", 3 }, { "slot_state", 7 } }));
}

TEST(OnlineLobby, OldAnswersOfTheServerDontUndoASlotChange)
{
	using std::chrono::seconds;
	const PostedSlotStates::Time start{ seconds(100) };
	PostedSlotStates posted;
	EXPECT_FALSE(posted.isOutdated(1, SLOT_EASY_AI, -1, start));

	posted.post(1, SLOT_RUSH_AI, -1, start);
	EXPECT_TRUE(posted.isOutdated(1, SLOT_EASY_AI, -1, start + seconds(1)));
	EXPECT_FALSE(posted.isOutdated(2, SLOT_EASY_AI, -1, start + seconds(1))) << "another slot";
	EXPECT_FALSE(posted.isOutdated(1, SLOT_RUSH_AI, -1, start + seconds(2))) << "confirmed";
	EXPECT_TRUE(posted.isOutdated(1, SLOT_EASY_AI, -1, start + seconds(3))) << "an older answer that arrives later";
	EXPECT_FALSE(posted.isOutdated(1, SLOT_EASY_AI, -1, start + seconds(5)));

	posted.post(1, SLOT_MAVERICK_AI, -1, start);
	EXPECT_FALSE(posted.isOutdated(1, SLOT_EASY_AI, -1, start + seconds(11))) << "the server refuses the change";

	posted.post(1, SLOT_OPEN, 42, start);
	EXPECT_TRUE(posted.isOutdated(1, SLOT_PLAYER, 42, start + seconds(1))) << "the kicked player";
	EXPECT_FALSE(posted.isOutdated(1, SLOT_PLAYER, 43, start + seconds(1))) << "somebody joined";
}

TEST(OnlineLobby, RemembersTheLastHostedPlayers)
{
	HostedSlots slots;
	slots[0].state = SLOT_PLAYER;
	slots[0].side = 4;
	slots[0].color = 2;
	slots[0].team = 1;
	slots[0].startPos = 3;
	slots[0].userID = 1234567890123;
	slots[1].state = SLOT_RUSH_AI;
	slots[1].team = 0;
	slots[2].state = SLOT_MAVERICK_AI;
	slots[2].aiCheats = TRUE;
	slots[3].state = SLOT_CLOSED;

	const HostedSlots read = readHostedSlots(writeHostedSlots(slots), 12, 8);
	for (Int i = 0; i < MAX_SLOTS; ++i)
	{
		EXPECT_EQ(read[i].state, slots[i].state) << i;
		EXPECT_EQ(read[i].side, slots[i].side) << i;
		EXPECT_EQ(read[i].color, slots[i].color) << i;
		EXPECT_EQ(read[i].team, slots[i].team) << i;
		EXPECT_EQ(read[i].startPos, slots[i].startPos) << i;
		EXPECT_EQ(read[i].aiCheats, slots[i].aiCheats) << i;
		EXPECT_EQ(read[i].userID, slots[i].userID) << i;
	}
}

TEST(OnlineLobby, IgnoresRememberedPlayersThatCannotExist)
{
	// State, side, color, team and start position that do not exist, then a good slot and a broken end.
	const HostedSlots read = readHostedSlots("9,0,0,0,0,0,-1/5,12,0,0,0,0,1/5,0,8,0,0,0,2/5,0,0,4,0,0,3/5,0,0,0,8,0,4/7,1,1,1,1,1,-1/x", 12, 8);
	for (Int i = 0; i < 5; ++i)
		EXPECT_EQ(read[i].state, SLOT_OPEN) << i;
	EXPECT_EQ(read[5].state, SLOT_RUSH_AI);
	EXPECT_EQ(read[6].state, SLOT_OPEN);
	EXPECT_EQ(readHostedSlots("", 12, 8)[0].state, SLOT_OPEN);
}
#endif
