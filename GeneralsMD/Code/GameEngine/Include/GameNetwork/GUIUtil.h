/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: GUIUtil.h //////////////////////////////////////////////////////
// Author: Matthew D. Campbell, Sept 2002

#pragma once

class AsciiString;
class GameWindow;
class GameInfo;

void ShowUnderlyingGUIElements( Bool show, const char *layoutFilename, const char *parentName,
															 const char **gadgetsToHide, const char **perPlayerGadgetsToHide );

void PopulateColorComboBox(Int comboBox, GameWindow *comboArray[], GameInfo *myGame, Bool isObserver = FALSE);
void PopulatePlayerTemplateComboBox(Int comboBox, GameWindow *comboArray[], GameInfo *myGame, Bool allowObservers );
void PopulateTeamComboBox(Int comboBox, GameWindow *comboArray[], GameInfo *myGame, Bool isObserver = FALSE);
void MakeRoomForNoRushInOptionsRow(GameWindow *startingCash, GameWindow *cashLabel,
	GameWindow *followingControl, Int shiftAt800Width);
GameWindow *CreateNoRushComboBox(GameWindow *startingCash, Int minutes);
void UpdateNoRushComboBox(GameWindow *combo, Int minutes);
Int GetNoRushComboBoxMinutes(GameWindow *combo);
void PopulateStartingCashComboBox(GameWindow *comboBox, GameInfo *myGame);
// GeneralsX @feature ClaudeCode 22/12/2026 Experimental player list rows for a Maverick or Rush AI without cheats.
void AddAIWithoutCheatsChoices(GameWindow *comboPlayer, Color color);

void EnableSlotListUpdates( Bool val );
Bool AreSlotListUpdatesEnabled();

void UpdateSlotList( GameInfo *myGame, GameWindow *comboPlayer[],
										GameWindow *comboColor[], GameWindow *comboPlayerTemplate[],
										GameWindow *comboTeam[], GameWindow *buttonAccept[],
										GameWindow *buttonStart, GameWindow *buttonMapStartPosition[] );

void EnableAcceptControls(Bool Enabled, GameInfo *myGame, GameWindow *comboPlayer[],
										GameWindow *comboColor[], GameWindow *comboPlayerTemplate[],
										GameWindow *comboTeam[], GameWindow *buttonAccept[], GameWindow *buttonStart,
										GameWindow *buttonMapStartPosition[], Int slotNum = -1);

// For push buttons made in code.
void SetPushButtonImages( GameWindow *button );

// Showing a saved match also sends GCM_SELECTED. Only the list of a human player can still be used, to remove the player.
Bool IsShownFromSavedMatch( const GameInfo *myGame, Int slotNum, Bool isPlayerList );

// GeneralsX @feature Bluejanis 15/12/2026 Select a saved match in a network lobby.
// Moves Select Map up and shrinks the map preview to make room.
GameWindow *CreateLoadGameButton( GameWindow *buttonSelectMap, GameWindow *windowMap, GameWindow *textEntryMapDisplay, const char *name );

// Row of buttons above the map list that limits it to maps for a number of players. The choice is kept for the
// next map selection as long as it includes the selected map.
void CreateMapPlayersFilter( GameWindow *mapList, GameWindow *radioButtonSystemMaps, const AsciiString &selectedMap );
Bool SelectMapPlayersFilter( Int controlID );		///< FALSE if the control does not belong to the filter
Int GetMapPlayersFilter();

// Turns a map selection screen into a list of the saved matches.
void ShowSavedMatches( GameWindow *parent, GameWindow *listbox, GameWindow *radioButtonSystemMaps,
										GameWindow *radioButtonUserMaps, const AsciiString &selectedMap );
