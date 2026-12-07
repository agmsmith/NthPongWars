/******************************************************************************
 * Nth Pong Wars, levels.c for loading levels, screens and other things.
 *
 * AGMS20251129 - Started this code file.
 *
 * This program is free software: you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the Free
 * Software Foundation, either version 3 of the License, or (at your option)
 * any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "levels.h"
#include "scores.h"

#ifndef NUL  /* Our end of string marker. */
  #define NUL ((char) 0)
#endif

const char kMagicWordCopyright[] = "Copyright";
const char kMagicWordVersion[] = "Version";

bool gVictoryModeFireButtonPress = true;
bool gVictoryModeJoystickPress = false;
bool gVictoryModeHighestTileCount = false;
bool gVictoryModeEditScores = false;
uint8_t gVictoryWinningPlayer = MAX_PLAYERS + 2;
uint8_t gLevelCounter = 0;

char gLevelName[MAX_LEVEL_NAME_LENGTH] = "TITLE";
char gWinnerNextLevelName[MAX_PLAYERS+2][MAX_LEVEL_NAME_LENGTH];
char gBookmarkedLevelName [MAX_LEVEL_NAME_LENGTH] = "TITLE";

uint16_t gVictoryTimeoutFrame = 0;
/* Frame counter when the current level times out and player 4 (the Fire
   button) is declared the winner.  Zero if the timeout isn't active.
   GameMode Score (for high score screens) resets the timeout to +15 seconds
   (assumes 20 frames per second) whenever someone does an edit action, so you
   have time to finish editing. */

static bool sFirstTileQuotaKeywordClears = true;
/* A flag that's set for each level load so we know that all tile quotas
   need to be cleared the first time we see the keyword for any tile quota. */

#define MAX_LEVEL_NUMERIC_ARGUMENTS 6
static int16_t sNumericArgumentsDecoded[MAX_LEVEL_NUMERIC_ARGUMENTS];


/* Checks the victory conditions and sets things up for loading the next level
   (depending on which player won).  Also updates the high scores.  Returns
   TRUE if the level was completed.
*/
bool VictoryConditionTest(void)
{
  uint8_t winningPlayer = MAX_PLAYERS + 2;
  /* 0 to 3 are players, 4 is Fire button, 5 is Timeout, 6 is invalid. */
  bool allPlayersDoneEditing = true;

  uint8_t i;
  player_pointer pPlayer;

  /* Find current highest score.  Include missing players. */

  uint16_t highestScore = 0;
  if (gVictoryModeHighestTileCount)
  {
    pPlayer = g_player_array;
    for (i = 0; i < MAX_PLAYERS; i++, pPlayer++)
    {
      uint16_t score = GetPlayerScore(i);
      if (score > highestScore)
        highestScore = score;
    }
  }

  /* Check all players (even no brainers, they have a score) to see if one is
     a winner that satisfies the current victory condition. */

  pPlayer = g_player_array;
  for (i = 0; i < MAX_PLAYERS; i++, pPlayer++)
  {
    /* First player whose tile count reaches the countdown goal wins.  Includes
       players who are missing in action; ones who got points then left the
       game. */

    if (gVictoryModeHighestTileCount)
    {
      if (highestScore >= g_ScoreGoal && GetPlayerScore(i) >= highestScore)
      {
        winningPlayer = i;
        pPlayer->win_count++;
        gLevelCounter++; /* Finished playing a game level, that counts. */
        UpdateHighScoresForLevelFinished();
        break;
      }
    }

    /* The rest of the victory conditions come from pressing a button, so you
       need an active player, no zombies allowed. */

    if (pPlayer->brain == BRAIN_INACTIVE)
      continue;

    /* All players are done editing ends a high score name editing level. */

    if (gVictoryModeEditScores)
    {
      /* Not Done editing or the player icon hasn't finished moving to the side
         of the screen so that the players get visual feedback that name
         editing has completed. */
      if (pPlayer->name_cursor_index >= 0 ||
      GET_FX_INTEGER(pPlayer->pixel_center_x) < 250)
        allPlayersDoneEditing = false;
    }

    /* Slide show mode: First player to press their fire button wins. */

    if (gVictoryModeFireButtonPress)
    {
      if (pPlayer->joystick_inputs & Joy_Button)
      {
        winningPlayer = i;
        break;
      }
    }

    /* First player to move their joystick selects the winner by what direction
       they moved it, or if they pressed the fire button. */

    if (gVictoryModeJoystickPress)
    {
      /* Make sure the joystick bits are contiguous, since we shift them around
         assuming that they are.  And that shifting the fire button gets us to
         MAX_PLAYERS.  Otherwise this joystick to player number code needs to
         be redone. */
      COMPILER_VERIFY(JOYSTICK_DIRECTION_MASK == 0b00001111);
      COMPILER_VERIFY(Joy_Button == 0b00010000);
      COMPILER_VERIFY(MAX_PLAYERS == 4);

      uint8_t buttonBits = pPlayer->joystick_inputs; /* Unused bits already 0 */
      if (buttonBits != 0)
      {
        uint8_t bitCount = 0;
        while ((buttonBits & 1) == 0)
        {
          buttonBits >>= 1;
          bitCount++;
        }
        winningPlayer = bitCount; /* Will be from 0 to 4 (MAX_PLAYER == 4). */
        break;
      }
    }
  }

  /* Now that all players have been scanned... */

  if (gVictoryModeEditScores)
  { /* High score editing over when everyone is done. */
    if (allPlayersDoneEditing)
      winningPlayer = MAX_PLAYERS; /* Fire button wins. */
  }

  /* Check for a level timeout if we don't have a winner yet. */

  if (gVictoryTimeoutFrame && (gVictoryTimeoutFrame == g_FrameCounter) &&
  (winningPlayer >= MAX_PLAYERS + 2))
    winningPlayer = MAX_PLAYERS + 1; /* Timeout "player" is the winner. */

  /* If we have a winner (or MAX_PLAYERS = 4 for fire button pressed in
     joystick mode or MAX_PLAYERS+1 == 5 for timeout), use their next level as
     the one we want to load next. */

  if (winningPlayer < MAX_PLAYERS + 2)
  {
    gVictoryWinningPlayer = winningPlayer;
    strcpy(gLevelName, gWinnerNextLevelName[winningPlayer]);

#if 1
    strcpy(g_TempBuffer, "Winner is player #");
    AppendDecimalUInt16(winningPlayer);
    strcat(g_TempBuffer, ", next level \"");
    strcat(g_TempBuffer, gLevelName);
    strcat(g_TempBuffer, "\".\n");
    DebugPrintString(g_TempBuffer);
#endif

    return true;
  }

  return false;
}


/* Internal utilities to read some text from the level file, and later we
   reused this code for high score files since we don't have space for stdio.h
   library file access.  Uses a temporary buffer to cache data so that it reads
   in larger more efficient chunks.  If the buffer is empty, refill it almost
   but not quite full (for undo reasons) from the already open level file.
*/
#define LEVEL_READ_BUFFER_SIZE 256 /* For easier wrap-around when reading. */
static FileHandleType sLevelFileHandle;
static uint8_t sLevelReadPosition;
static uint8_t sLevelWritePosition;
static char *sLevelBuffer; /* Points to a temporary on-stack buffer. */

/* Read the next byte, refill the buffer if needed, returns 0 on end of file.
*/
static char LevelReadByte(void)
{
  if (sLevelReadPosition != sLevelWritePosition)
    return sLevelBuffer[sLevelReadPosition++];

  /* Buffer is empty, refill all but one byte, so we can read ahead and then
     put back that byte without the buffer suddenly seeming to be empty. */

  uint16_t amountToRead =
    (LEVEL_READ_BUFFER_SIZE - 1) - (uint16_t) sLevelWritePosition;
  if (amountToRead <= 0)
  {
    /* Read at least one byte.  Happens when on the last byte in the buffer. */
    amountToRead = 1;
  }
  uint16_t amountRead = rn_fileHandleReadSeq(sLevelFileHandle,
    sLevelBuffer + sLevelWritePosition, 0 /* buffer offset */, amountToRead);
  if (amountRead == 0)
    return NUL; /* End of file or error, return zero character. */
  sLevelWritePosition += amountRead;
  return sLevelBuffer[sLevelReadPosition++];
}


/* Undoes a read of one byte of the level file.  Can only call once in a row
   since the buffer filling is only guaranteed to not overwrite just the last
   read byte.  Also, don't call this if you got end of file.
*/
static void LevelUndoReadByte(void)
{
  sLevelReadPosition--;
}


/* Look at the next byte, but put it back in the buffer for later reading.
   This is so you can read ahead a bit to remove leading spaces etc.
*/
static char LevelPeekNextByte(void)
{
  char letter = LevelReadByte();
  if (letter != 0)
    LevelUndoReadByte();
  return letter;
}


/* Skip spaces and tabs until a non-blank character or end of file.  Returns
   FALSE when it hits end of file, TRUE otherwise.
*/
static bool LevelSkipSpaces(void)
{
  while (true)
  {
    char letter = LevelReadByte();

    if (letter == 0) /* End of file. */
      return false;

    if (!isblank(letter)) /* Undo the read, no more spaces, done. */
    {
      LevelUndoReadByte();
      break;
    }
  }
  return true;
}


/* Read everything until the next end of line.  Then skip past multiple end of
   line (LF, CR) characters until the start of the next line with something on
   it.  That means it works for both LF and CRLF terminated lines.  The CR/LF
   characters are not added to the buffer.  If it runs out of buffer space, it
   fills as much as it could then skips over the rest of the line data.
   Returns true if it read some data, false if it ran into end of file
   immediately while trying to read data.  Buffer will be NUL terminated.
   BufferSize should be at least 2, max 255, zero will trash memory, 1 will
   have spurious end of file indications.
*/

/* We quite often call LevelReadLine() with g_TempBuffer as the buffer and a
   hard coded 255 as the buffer size (actual size may be larger than fits in
   a byte).  Make sure that hard coded 255 is safe to use. */
COMPILER_VERIFY(sizeof(g_TempBuffer) >= 255);

static bool LevelReadLine(char *Buffer, uint8_t BufferSize)
{
  char *pDest = Buffer;
  uint8_t dataSize = BufferSize - 1; /* Save space for final NUL character. */
  uint8_t sizeSoFar = 0;
  char letter = NUL;
  while (true)
  {
    letter = LevelReadByte();
    if (letter == NUL || letter == 10 /* LF */ || letter == 13 /* RET */)
      break;
    if (sizeSoFar < dataSize)
    {
      *pDest++ = letter;
      sizeSoFar++;
    }
  }
  *pDest = NUL; /* Terminate the buffer string. */

  if (letter == NUL)
    return (sizeSoFar != 0); /* FALSE if end of file before any data read. */

  /* Now skip over further LF and CR characters. */

  while (true)
  {
    char letter = LevelReadByte();

    if (letter == NUL) /* End of file. */
      break;

    if (letter != 10 /* line feed */ && letter != 13 /* carriage return */)
    { /* Start of the next line, unread it and we're done. */
      LevelUndoReadByte();
      break;
    }
  }
  return true;
}


/* Read to the start of the next line.  Useful for skipping over the remainder
   of a line that you don't want to process. */
static bool LevelReadToStartOfNextLine(void)
{
  char Buffer[10];
  return LevelReadLine(Buffer, sizeof(Buffer));
}


/* Read a word from the level file.  Stops at the delimiter (it gets consumed)
   or end of line (doesn't get consumed) or NUL.  If there is more text than
   will fit in the buffer, read and skip the excess.  Fills the given Buffer
   with the text up to but not including the delimiter and adds a NUL.
   Returns FALSE if end of file was encountered before any data was read.
   BufferSize should be at least 2, max 255, zero will trash memory, 1 will
   have spurious end of file indications.
*/
static bool LevelReadWord(
  char *Buffer, uint8_t BufferSize, char Delimiter)
{
  char *pDest = Buffer;
  uint8_t dataSize = BufferSize - 1; /* Save space for final NUL character. */
  uint8_t sizeSoFar = 0;
  char letter = NUL;

  while (true)
  {
    letter = LevelReadByte();
    if (letter == NUL || letter == Delimiter)
      break;
    if (letter == 13 || letter == 10) /* Carriage return or line feed. */
    { /* Leave the end of line intact, so it can be read after this word.
         Also means that if you do several read words in a row, they will all
         return empty strings when you are up against the end of the line. */
      LevelUndoReadByte();
      break;
    }
    if (sizeSoFar < dataSize)
    {
      *pDest++ = letter;
      sizeSoFar++;
    }
  }
  *pDest = NUL;

  /* Returns FALSE when end of file was hit before reading any data. */
  return !(sizeSoFar == 0 && letter == NUL);
}


/* Read a line and trim off leading and trailing spaces and tabs.  Returns TRUE
  if successful, FALSE at end of file.
*/
static bool LevelReadAndTrimLine(char *Buffer, uint8_t BufferSize)
{
  if (!LevelSkipSpaces())
    return false;
  if (!LevelReadLine(Buffer, BufferSize))
    return false;

  uint8_t length = strlen(Buffer);
  if (length <= 0)
    return true;

  char *pChar = Buffer - 1 + length; /* Point at the last non-NUL character. */
  while (pChar >= Buffer)
  {
    if (!isblank(*pChar))
      break; /* Terminate the string just after the last non-blank character. */
    pChar--;
  }
  pChar[1] = NUL;
  return true;
}


/* Read some the comma separated arguments following a keyword, converting to
   binary and storing in sNumericArgumentsDecoded[].  The number of arguments
   is specified, if there are fewer then unfilled elements of the array will
   be zero.  Returns FALSE if no data at all was read (usually due to end of
   file).  Doesn't read the remainder of the line after the last number and
   comma, so you may need to purge that.
*/
static bool LevelReadNumericArguments(uint8_t NumberOfArguments)
{
  uint8_t i, maxCount;
  char numberText[10];
  bzero(sNumericArgumentsDecoded, sizeof(sNumericArgumentsDecoded));

  maxCount = MAX_LEVEL_NUMERIC_ARGUMENTS;
  if (NumberOfArguments < maxCount)
    maxCount = NumberOfArguments;
  for (i = 0; i < maxCount; i++)
  {
    if (!LevelReadWord(numberText, sizeof(numberText), ','))
      break; /* End of file. */
    sNumericArgumentsDecoded[i] = atoi(numberText);
  }

#if 0
    strcpy(g_TempBuffer, "Read ");
    AppendDecimalUInt16(i);
    strcat(g_TempBuffer, " numeric arguments: ");
    uint8_t j;
    for (j = 0; j < i; j++)
    {
      AppendDecimalUInt16(sNumericArgumentsDecoded[j]);
      if (j + 1 != i)
        strcat(g_TempBuffer, ", ");
    }
    strcat(g_TempBuffer, ".\n");
    DebugPrintString(g_TempBuffer);
#endif

  return i > 0; /* TRUE if at least one number was successfully read. */
}


/* This keyword loads a screen (*.NFUL[1-3], *.NSCR, *.NTWF, *.NCHR) graphic,
   defaulting to .NSCR if an extension isn't specified.  Returns true if you
   can continue processing, false to abort the level file load.  Should usually
   print a debug message if that happens.
*/
bool KeywordScreen(void)
{
  char screenFileName[MAX_FILE_NAME_LENGTH];
  if (!LevelReadAndTrimLine(screenFileName, sizeof(screenFileName)))
    return true; /* Just ignore missing file name lines. */

  return LoadScreen(screenFileName);
}


/* This draws some text on the screen, using whatever font is currently loaded.
   You specify a line to start drawing the text, left margin for the first line
   and then left margin for subsequent lines (in case you want to indent a
   paragraph) and right margin.  The text will be wrapped to fill that spot,
   possibly taking up several lines if needed.  Magic words are recognised and
   replace the text with something else.
*/
bool KeywordTextOnScreen(void)
{
  /* Read the line number, first left margin, subsequent left, right margin. */

  if (!LevelReadNumericArguments(4))
    return false;
  SoundUpdateIfNeeded();

  /* Yes, vdp_setCursor2() has input sanity checking. */
  vdp_setCursor2(sNumericArgumentsDecoded[1] /* column */,
    sNumericArgumentsDecoded[0] /* row */);

  /* Read the line of text from the level file and print it. */

  if (!LevelReadAndTrimLine(g_TempBuffer, 255))
    return false;
  SoundUpdateIfNeeded();

  char *pText = (char *) StockTextMessages(g_TempBuffer); /* Takes a while. */
  SoundUpdateIfNeeded(); /* After this, vdpIsReady is zero for a while. */

  /* Wait for the start of a video frame blank.  So that the text doesn't get
     mangled while writing to the screen.  But don't reset vdpIsReady like
     vdp_waitVDPReadyInt() does since that messes up SoundUpdateIfNeeded() and
     the sound then lags. */
  while (vdpIsReady < 3)
    ; /* Busy wait for the next frame start, plus a bit to match music speed. */

  vdp_printJustified(
    pText, sNumericArgumentsDecoded[2], sNumericArgumentsDecoded[3]);

  return true;
}


/* This keyword loads the background music (*.CHIPNSFX).
*/
bool KeywordBackgroundMusic(void)
{
  char musicFileName[MAX_FILE_NAME_LENGTH];
  if (!LevelReadAndTrimLine(musicFileName, sizeof(musicFileName)))
    return true;
  PlayMusic(musicFileName);
  return true;
}


/* Make the current level end after a given number of seconds. */
bool KeywordPlayTimeout(void)
{
  if (!LevelReadNumericArguments(1))
    return false;
  gVictoryTimeoutFrame = sNumericArgumentsDecoded[0] * 20 /* Assume 20hz */;

  if (gVictoryTimeoutFrame != 0)
  { /* User wants a timeout, we need a global frame number to trigger it. */
    gVictoryTimeoutFrame += g_FrameCounter;
    if (gVictoryTimeoutFrame == 0)
      gVictoryTimeoutFrame = 1; /* Handle rare case of hitting zero. */
  }

  return true;
}


/* This keyword specifies the base level name for the next level.  It is
   followed by a player identification, either "All" or "P0", "P1", "P2",
   "P3" or a joystick direction + Fire + Timeout to identify which next level
   gets set.  The player is followed by a comma and the level name is the rest
   of the line.
*/
bool KeywordLevelNext(void)
{
  char levelName[MAX_LEVEL_NAME_LENGTH];
  char playerName[8]; /* Longest is "Timeout" */

  uint8_t iPlayer = MAX_PLAYERS + 3;
  /* 0 to 3 are players, 4 is Fire button, 5 is Timeout, 6 is All, 7 is none. */

  static struct LevelOptionStruct {
    const char *optionWord;
    uint8_t playerNumber;
  } sLevelNextOptions[] = {
    {"All", MAX_PLAYERS + 2},
    {"P0", 0},
    {"P1", 1},
    {"P2", 2},
    {"P3", 3},
    {"Left", 0},
    {"Down", 1},
    {"Right", 2},
    {"Up", 3},
    {"Fire", 4},
    {"Timeout", 5},
    {NULL, MAX_PLAYERS + 3}
  };

  /* Get the player number, 0 to 3 for normal players, or 4 for Fire button,
     or 5 for Timeout, or 6 to signify all players.  MAX_PLAYERS+3 == 7 for
     invalid. */

  if (!LevelReadWord(playerName, sizeof(playerName), ','))
    goto ErrorExit;

  struct LevelOptionStruct *pOption;
  pOption = sLevelNextOptions;
  const char *optionWord;
  while ((optionWord = pOption->optionWord) != NULL)
  {
    if (strcasecmp(playerName, optionWord) == 0)
    {
      iPlayer = pOption->playerNumber;
      break;
    }
    pOption++;
  }
  if (iPlayer >= MAX_PLAYERS + 3)
    goto ErrorExit; /* No recognised option found. */

  if (!LevelReadAndTrimLine(levelName, sizeof(levelName)))
    goto ErrorExit;

  /* Copy the name to the appropriate player's NextLevel file name. */

  if (iPlayer < MAX_PLAYERS + 2)
    strcpy(gWinnerNextLevelName[iPlayer], levelName);
  else /* All players picked.  iPlayer == MAX_PLAYERS + 2 */
  {
    uint8_t i;
    for (i = 0; i < MAX_PLAYERS + 2; i++)
      strcpy(gWinnerNextLevelName[i], levelName);
  }
  return true;

ErrorExit:
  DebugPrintString("LevelNext: needs P0 to P3, All, "
    "Up/Down/Left/Right/Fire/Timeout then a comma & level name.\n");
  return false;
}


/* Save a named level for use later.  Possibly many levels later.
*/
bool KeywordLevelBookmark(void)
{
  LevelReadAndTrimLine(gBookmarkedLevelName, sizeof(gBookmarkedLevelName));
  return true;
}


/* Remove all the players from the game.  Lets you have an AI only game.  Also
   marks the end of the previous series of levels - reset scores etc.
*/
bool KeywordRemovePlayers(void)
{
  /* Throw away the rest of this line, it's not used. */
  LevelReadToStartOfNextLine();

  DeassignPlayersFromDevices();
  gLevelCounter = 0; /* Global count of levels played so far. */

  /* Reset player scores to zero. */

  player_pointer pPlayer = g_player_array;
  uint8_t iPlayer;
  for (iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++, pPlayer++)
  {
    pPlayer->score_cumulative = 0;
    pPlayer->win_count = 0;
  }

  /* Remove editability of local high score table entries; that game is over. */

  high_score_pointer pScore = g_LocalHighScores;
  uint8_t iScore;
  for (iScore = 0; iScore < MAX_SCORE_TABLE_ENTRIES; iScore++, pScore++)
    pScore->editable_by_player = MAX_PLAYERS; /* Score now part of history. */

  return true;
}


/* Set the desired number of players.  More AI players get added (or removed)
  every few seconds to meet this quota if there are empty or excess players.
*/
bool KeywordDesiredPlayers(void)
{
  if (!LevelReadNumericArguments(1))
    return false;
  gLevelDesiredNumberOfPlayers = sNumericArgumentsDecoded[0];
  return true;
}


/* Set the starting point of each AI player's code.  That will set the program
   they are using and thus their behaviour.
*/
bool KeywordAIPlayerCodeStart(void)
{
  if (!LevelReadNumericArguments(MAX_PLAYERS))
    return false;

  uint8_t iPlayer;
  for (iPlayer = 0; iPlayer < MAX_PLAYERS; iPlayer++)
    g_target_start_indices[iPlayer] = sNumericArgumentsDecoded[iPlayer];

  return true;
}


/* When playing in countdown mode, the first player to reach this many tiles in
   their colour wins.  The count starts at this value and counts down about once
   per second.  If you don't specify it, it gets set to the number of tiles in
  the level.
*/
bool KeywordCountdownStart(void)
{
  if (!LevelReadNumericArguments(1))
    return false;
  gVictoryStartingTileCount = sNumericArgumentsDecoded[0];

  return true;
}


/* How should this level be run?  Should the game engine be turned on?  Or is
   it just a static screen waiting for a button press?  Set up the appropriate
   things for the selected mode.
*/
bool KeywordGameMode(void)
{
  char modeName[MAX_FILE_NAME_LENGTH];
  if (!LevelReadAndTrimLine(modeName, sizeof(modeName)))
    return true; /* Early end of file.  Leave mode unchanged. */

  gVictoryModeEditScores = false;
  gVictoryModeFireButtonPress = false;
  gVictoryModeHighestTileCount = false;
  gVictoryModeJoystickPress = false;

  if (strcasecmp(modeName, "Slide") == 0)
  {
    gVictoryModeFireButtonPress = true;
  }
  else if (strcasecmp(modeName, "Trivia") == 0)
  {
    gVictoryModeJoystickPress = true;
  }
  else if (strcasecmp(modeName, "PongWar") == 0)
  {
    gVictoryModeHighestTileCount = true;
  }
  else if (strcasecmp(modeName, "Scores") == 0)
  {
    gVictoryModeEditScores = true;

    /* No actual game play tile area window in this mode, player sprites can
       move around whole screen, as cursors for name editing. */
    g_sprite_window_offset_x = -PLAYER_SCREEN_TO_SPRITE_OFFSET;
    g_sprite_window_offset_y =
      -PLAYER_SCREEN_TO_SPRITE_OFFSET - 1 /* For sprite hardware -1 */;
    g_play_area_col_for_screen = 0;
    g_play_area_row_for_screen = 0;

    /* Players without score entries can't edit their names. */
    uint8_t iPlayer;
    player_pointer pPlayer;
    for (iPlayer = 0, pPlayer = g_player_array; iPlayer < MAX_PLAYERS;
    iPlayer++, pPlayer++)
    {
      pPlayer->name_cursor_index = -1; /* Editing state initially Done. */
    }
  }
  else
  {
    DebugPrintString("Unrecognised GameMode: \"");
    DebugPrintString(modeName);
    DebugPrintString("\", try Slide, Trivia, PongWar, Scores.\n");
    gVictoryModeFireButtonPress = true;
  }

  return true;
}


/* Set the size of the game board, width and height in tiles.
*/
bool KeywordBoardSize(void)
{
  if (!LevelReadNumericArguments(2))
    return false;

  uint8_t width = sNumericArgumentsDecoded[0];
  uint8_t height = sNumericArgumentsDecoded[1];

  /* Sanity check and use the numbers. */

  if (width <= 0)
    width = 1;
  g_play_area_width_tiles = width;

  if (height <= 0)
    height = 1;
  g_play_area_height_tiles = height;

  if (!InitTileArray())
  {
    strcpy(g_TempBuffer, "BoardSize of ");
    AppendDecimalUInt16(width);
    strcat(g_TempBuffer, "x");
    AppendDecimalUInt16(height);
    strcat(g_TempBuffer, " is too big to fit in memory.\n");
    DebugPrintString(g_TempBuffer);

    /* Go back to a safe size so we don't crash with no board. */

    g_play_area_width_tiles = 20;
    g_play_area_height_tiles = 15;
    return false;
  }
  return true;
}


/* Set the rectangle on the screen where the game board will be drawn.  Can be
   smaller or larger than the actual board size.  Tiles won't get drawn outside
   the rectangle, and non-existent tiles won't get drawn at all.  The four
   arguments after the keyword are X character position of top left corner
   (0 to 31), Y of top left corner (0 to 23), width in tiles, height in tiles.
*/
bool KeywordBoardScreen(void)
{
  COMPILER_VERIFY(MAX_LEVEL_NUMERIC_ARGUMENTS >= 6);
  if (!LevelReadNumericArguments(6))
    return false;

  g_screen_top_X_tiles = sNumericArgumentsDecoded[0];
  g_screen_top_Y_tiles = sNumericArgumentsDecoded[1];
  g_screen_width_tiles = sNumericArgumentsDecoded[2];
  g_screen_height_tiles = sNumericArgumentsDecoded[3];
  g_play_area_col_for_screen = sNumericArgumentsDecoded[4];
  g_play_area_row_for_screen = sNumericArgumentsDecoded[5];

  ActivateTileArrayWindow();
  return true;
}


/* Read tile data from the level file and set tiles and initial player
   positions.  Stops on a line with "END".  Ignores spaces and comment lines.
*/
bool KeywordBoardTileData(void)
{
  uint8_t row = 0;
  while (LevelReadAndTrimLine(g_TempBuffer, 255))
  {
    SoundUpdateIfNeeded();

    if (strcasecmp(g_TempBuffer, "END") == 0)
      break; /* End of the tile data. */
    if (g_TempBuffer[0] == '#')
      continue; /* Skip over comment lines. */

    /* Decode the tiles in the line. */

    uint8_t column = 0;
    const char *pChar;
    char letter;
    for (pChar = g_TempBuffer; (letter = *pChar) != 0; pChar++)
    {
      if (isblank(letter))
        continue; /* Skip blanks between tile codes. */

      /* Convert the level file letter to a tile type. */
      tile_owner tileType;
      for (tileType = 0; tileType < OWNER_MAX; tileType++)
      {
        if (g_TileOwnerLetters[tileType] == letter)
          break;
      }

      /* Default unknown tile types to empty tiles. */
      if (tileType >= OWNER_MAX)
        tileType = OWNER_EMPTY;

      tile_pointer pTile = TileForColumnAndRow(column, row);
      if (pTile == NULL)
        break; /* Ignore the rest of this line, no tiles here. */
      SetTileOwner(pTile, tileType);

      /* If it is a player coloured tile, move the player there.  And upgrade
         the tile to fully aged. */

      uint8_t iPlayer = tileType - OWNER_PLAYER_1;
      if (iPlayer < MAX_PLAYERS)
      {
        player_pointer pPlayer = g_player_array + iPlayer;
        pPlayer->starting_level_pixel_x = pTile->pixel_center_x;
        pPlayer->starting_level_pixel_y = pTile->pixel_center_y;

        /* Also make it a fully aged / solid tile.  Mostly useful for the
           classic Pong Wars look. */
        pTile->age = 7;
      }

      /* Successfully set one tile, advance to the next column. */
      column++;
    }

    if (column > 0) /* If we read something, count this as a row. */
      row++;
  }

  return row > 0; /* TRUE if we actually read anything. */
}


/* Read a tile type and quota number from the level file.  Set the corresponding
   quota for that kind of power-up.  If it's the first time, clear all the
   power-ups.
*/
bool KeywordTileQuota(void)
{
  if (sFirstTileQuotaKeywordClears)
  {
    bzero(g_TileOwnerQuotas, sizeof(g_TileOwnerQuotas));
    sFirstTileQuotaKeywordClears = false;
  }

  /* Read the tile type code. */
  if (!LevelReadWord(g_TempBuffer, 255, ','))
    return false;

  /* Convert the level file letter to a tile type.  Do nothing fatal for
     unknown possibly future level codes. */
  tile_owner tileType;
  for (tileType = 0; tileType < OWNER_MAX; tileType++)
  {
    if (g_TileOwnerLetters[tileType] == g_TempBuffer[0])
      break;
  }

  /* Read the quota number. */

  if (!LevelReadNumericArguments(1))
    return false;
  uint8_t quotaAmount = sNumericArgumentsDecoded[0];

  /* Default unknown tile types ignored. */
  if (tileType < OWNER_MAX)
    g_TileOwnerQuotas[tileType] = quotaAmount;

  return true;
}


/* Set up a high score display using the given high score listing, which may
   need to be loaded here.  Data overwrites the tile array.
*/
bool KeywordScorePage(void)
{
  if (gVictoryModeHighestTileCount) /* If this level uses tiles, no scores. */
    return false;

  char scorePageName[MAX_HIGH_SCORE_TABLE_NAME_LENGTH+1];
  if (!LevelReadAndTrimLine(scorePageName, sizeof(scorePageName)))
    return false; /* Early end of file.  Something went wrong. */

  high_score_table_type scoreType;
  for (scoreType = 0; scoreType < HIGH_SCORE_TABLE_MAX; scoreType++)
  {
    if (strcasecmp(scorePageName, g_TableTypeNames[scoreType]) == 0)
      break;
  }
  if (scoreType >= HIGH_SCORE_TABLE_MAX)
    return false;
  g_LoadedScoreTableType = scoreType;

  /* Reuse tile memory for the scores. */
  g_play_area_num_tiles = 0;
  g_play_area_end_tile = g_tile_array;
  g_LoadedHighScores = g_tile_array;

  memcpy(g_LoadedHighScores, g_LocalHighScores, sizeof(g_LocalHighScores));
  if (scoreType == HIGH_SCORE_TABLE_LOCAL)
    return true;

  /* Read scores from a file or from a server on the Internet. */
  ReadHighScoreTable(scoreType, g_LoadedHighScores); /* If fails, uses local. */
  return true;
}


/* The speed at which velocity starts being reduced by friction.  In quarter
   pixels speed per frame.
*/
bool KeywordPhysicsFrictionSpeed(void)
{
  if (!LevelReadNumericArguments(1))
    return false;

  g_FrictionSpeed = sNumericArgumentsDecoded[0];
  INT_TO_FX(g_FrictionSpeed, g_FrictionSpeedFx);
  DIV2Nth_FX(g_FrictionSpeedFx, 2); /* Divide by 4 = quarters */
  return true;
}


/* The amount of velocity to remove due to friction, as a power of 2.  Divides
   velocity by 2**n and then subtracts that from the velocity.
*/
bool KeywordPhysicsFrictionShift(void)
{
  if (!LevelReadNumericArguments(1))
    return false;

  g_FrictionShift = sNumericArgumentsDecoded[0];
  return true;
}


/* Increase the velocity of a colliding player by this many quarter pixels per
   frame.
*/
bool KeywordPhysicsSeparatePlayersSpeed(void)
{
  if (!LevelReadNumericArguments(1))
    return false;

  INT_TO_FX(sNumericArgumentsDecoded[0], g_SeparationVelocityFxAdd);
  DIV2Nth_FX(g_SeparationVelocityFxAdd, 2); /* Divide by 4 = quarters */
  return true;
}


/*  If the player is moving at or faster than this many quarter pixels per
    physics step, add more steps.
*/
bool KeywordPhysicsMoreStepsSpeed(void)
{
  if (!LevelReadNumericArguments(1))
    return false;

  g_PhysicsStepSizeLimit = sNumericArgumentsDecoded[0];
  if (g_PhysicsStepSizeLimit <= 0)
    g_PhysicsStepSizeLimit = 1;
  return true;
}


/* How fast can the players turn?  Measured in quarter pixels per frame.
*/
bool KeywordPhysicsTurnRate(void)
{
  if (!LevelReadNumericArguments(1))
    return false;

  g_PhysicsTurnRate = sNumericArgumentsDecoded[0];
  INT_TO_FX(g_PhysicsTurnRate, g_TurnRateFx);
  DIV2Nth_FX(g_TurnRateFx, 2); /* Divide by 4 = quarters */
  return true;
}


/* How close does the player have to be to a target to have reached it?
*/
bool KeywordTargetHitDistance(void)
{
  if (!LevelReadNumericArguments(1))
    return false;

  g_TargetHitDistance = sNumericArgumentsDecoded[0];
  return true;
}


/* Do we have tiles which have multiple ages, getting more solid as they are
   passed over?
*/
bool KeywordTileAgeFeature(void)
{
  if (!LevelReadNumericArguments(1))
    return false;

  g_TileAgeFeature = (sNumericArgumentsDecoded[0] != 0);
  return true;
}


/* Turn on or off the automatic scrolling to follow an active player.
*/
bool KeywordAutoBoardScrollFeature(void)
{
  if (!LevelReadNumericArguments(1))
    return false;

  g_scroll_to_follow_player = (sNumericArgumentsDecoded[0] != 0);
  return true;
}


/******************************************************************************
 * Handle all level keywords.  We have a table of the word and the
 * corresponding function to call (in order of most frequent first).
 */

typedef bool (*KeywordFunctionPointer)(void);
/* Generic function to read and process a keyword.  Returns FALSE to abort. */

typedef struct KeyWordCallStruct {
  const char *keyword;
  KeywordFunctionPointer function;
} *KeyWordCallPointer;

static struct KeyWordCallStruct kKeywordFunctionTable[] = {
  {"LevelNext", KeywordLevelNext},
  {"ScreenText", KeywordTextOnScreen},
  {"TileQuota", KeywordTileQuota},
  {"Music", KeywordBackgroundMusic},
  {"Screen", KeywordScreen},
  {"LevelBookmark", KeywordLevelBookmark},
  {"PlayTimeout", KeywordPlayTimeout},
  {"DesiredPlayerCount", KeywordDesiredPlayers},
  {"AIPlayerCodeStart", KeywordAIPlayerCodeStart},
  {"InitialCount", KeywordCountdownStart},
  {"GameMode", KeywordGameMode},
  {"BoardSize", KeywordBoardSize},
  {"BoardScreen", KeywordBoardScreen},
  {"BoardTileData", KeywordBoardTileData},
  {"BoardScroll", KeywordAutoBoardScrollFeature},
  {"ScorePage", KeywordScorePage},
  {"PhysicsFrictionSpeed", KeywordPhysicsFrictionSpeed},
  {"PhysicsFrictionShift", KeywordPhysicsFrictionShift},
  {"PhysicsSeparatePlayersSpeed", KeywordPhysicsSeparatePlayersSpeed},
  {"PhysicsMoreStepsSpeed", KeywordPhysicsMoreStepsSpeed},
  {"PhysicsTurnRate", KeywordPhysicsTurnRate},
  {"TargetHitDistance", KeywordTargetHitDistance},
  {"TileAgeFeature", KeywordTileAgeFeature},
  {"RemovePlayers", KeywordRemovePlayers},
  {NULL, NULL}
};

/* Read the level file keyword by keyword.  Returns FALSE on abort, usually
   something wrong about the level file, like bad tile map syntax.
*/
static bool ProcessLevelKeywords(void)
{
  #define MAX_LEVEL_KEYWORD_LENGTH 32
  char keyWord[MAX_LEVEL_KEYWORD_LENGTH];

  sFirstTileQuotaKeywordClears = true;

  while (true)
  {
    SoundUpdateIfNeeded();

    /* Read the next keyword.  Skip leading spaces.  Skip comment lines. */

    if (!LevelSkipSpaces())
      break; /* Hit end of file. */

    if (LevelPeekNextByte() == '#')
    {
      /* Just read the rest of the line and discard it. */
      if (!LevelReadLine(keyWord, sizeof(keyWord)))
        break; /* End of file encountered. */
      continue; /* Continue on to the next line after the comment. */
    }

    if (!LevelReadWord(keyWord, sizeof(keyWord), ':'))
      break; /* End of file encountered.  Job done. */

    if (keyWord[0] == 0) /* Empty line keyword, discard rest of line. */
    {
      if (!LevelReadAndTrimLine(keyWord, sizeof(keyWord)))
        break; /* End of file while discarding. */
      continue;
    }

    strcpy(g_TempBuffer, "Now doing level keyword \"");
    strcat(g_TempBuffer, keyWord);
    strcat(g_TempBuffer, "\".\n");
    DebugPrintString(g_TempBuffer);

    if (!LevelSkipSpaces()) /* For convenience, skip spaces after the colon. */
      break; /* Hit end of file, always need a value after the keyword. */

    /* Got the keyword, do special processing for each one. */

    KeyWordCallPointer pKeywordCall = kKeywordFunctionTable;
    while (pKeywordCall->keyword != NULL)
    {
      if (strcasecmp(pKeywordCall->keyword, keyWord) == 0)
      {
        if (!pKeywordCall->function())
          return false; /* Abort, abort! */
        break; /* Processed this keyword, don't bother searching further. */
      }
      pKeywordCall++;
    }
    if (pKeywordCall->keyword == NULL)
    { /* Unknown keyword, print a debug message and discard the rest. */
      strcpy(g_TempBuffer, "Unknown keyword \"");
      strcat(g_TempBuffer, keyWord);
      strcat(g_TempBuffer, "\".\n");
      DebugPrintString(g_TempBuffer);
      if (!LevelReadAndTrimLine(keyWord, sizeof(keyWord)))
        break; /* End of file while discarding the rest of the line. */
    }
  }
  return true;
}


/* Loads the named level file, with the base name in gLevelName.  Will be
   converted to a full file name and searched for locally, on the Nabu server
   and on Alex's web site.  Returns FALSE if it couldn't find the file, or if
   the name is "Quit" or there is a fixable syntax error.  If the name is
   "Bookmark" then it will load the previously saved bookmarked level name.
   Loading sets up related things as it loads, like the game tile area size or
   background music.  Since it is a line by line keyword based file, it can
   successfully load garbage without doing anything (you'll end up playing
   the previous level again).
*/
bool LoadLevelFile(void)
{
  /* Do Quit before resetting level things (like the frame counter), so we
     have better debug info.  And a bookmark could be quit too. */

  if (strcasecmp(gLevelName, "Bookmark") == 0)
  {
    DebugPrintString("Using bookmarked level.\n");
    strcpy(gLevelName, gBookmarkedLevelName);
  }

  if (strcasecmp(gLevelName, "Quit") == 0)
  {
    DebugPrintString("Quit level.\n");
    return false;
  }

  /* Some things that need to be reset at the start of a level. */
  gVictoryWinningPlayer = MAX_PLAYERS + 2;
  gVictoryTimeoutFrame = 0;
  gLevelDesiredNumberOfPlayers = MAX_PLAYERS;

  sLevelFileHandle = OpenDataFile(gLevelName, "LEVEL", NULL /* No size */);
  if (sLevelFileHandle == BAD_FILE_HANDLE)
    return false; /* OpenDataFile will have printed an error message. */
  DebugPrintString("Now loading level file \"");
  DebugPrintString(g_TempBuffer);
  DebugPrintString("\".\n");

  char levelBuffer[LEVEL_READ_BUFFER_SIZE];
  sLevelBuffer = levelBuffer; /* Save a pointer to the start of the buffer. */

  /* Reinitialise our local file buffering system to be empty. */
  sLevelReadPosition = 0;
  sLevelWritePosition = 0;

  /* Load the level! */
  bool returnCode = ProcessLevelKeywords();

  CloseDataFile(sLevelFileHandle);
  sLevelFileHandle = BAD_FILE_HANDLE;
  sLevelBuffer = NULL;

  /* Force redraw of all tiles, and in the possibly moved on-screen window.
     Lets you see the tiles, rather than whatever leftover graphics are on
     screen.  But only when in a game mode that displays the board. */
  if (gVictoryModeHighestTileCount)
  {
    ActivateTileArrayWindow();
    MakeAllTilesDirty();
  }

  /* Reset player things (like scores, position, velocity) and a few other
     things too that are level specific, now that the new level has loaded. */
  InitialisePlayersForNewLevel();

  /* Do after tiles & players set up: calc initial score. */
  InitialiseScoreDisplay();

  /* Remove extra keystrokes and joystick actions from the input queue, so a
     stale joystick action doesn't take over an AI player or skip to the next
     level too early. */
#ifdef NABU_H
  while (isKeyPressed())
    getChar();
  g_KeyboardFakeJoystickStatus = 0;
  bzero(g_JoystickStatus, sizeof(g_JoystickStatus));
#endif /* NABU_H */

  return returnCode;
}


/* Returns one of several stock text messages when given a keyword.  May use
   g_TempBuffer or maybe not.  Returns your MagicWord if it doesn't know
   that magic word.  Currently recognises "Copyright" and "Version",
   and various score values prefixed by "ScoreN", where N is player 0 to 3.
   "ScoreNCumulative" - accumulated score for a player over several levels,
   "ScoreNLastLevel" - score in the just finished level for a player,
   For the high score table data, "HighN" will get the table entry at row
   0 (best player) to 9 (tenth best).  The particular table depends on which
   one was loaded by the ScorePage keyword (local, all time, daily, etc).
   "HighNScore" - The score from the high score table,
   "HighNName" - the name of the player,
   "HighNWins" - number of levels won in the game by the player,
   "HighNLevels" - total number of levels in the game,
   "HighNDate" - the date when the score was achieved,
   "HighNShortDate" - a shorter format of the date.
*/
#define MAX_MAGIC_SCORE_WORDS 6
#define MAX_MAGIC_SCORE_NUMERIC_NAME 3 /* First 3 are numbers, [3] is name */
static const char *sStockFieldNames[MAX_MAGIC_SCORE_WORDS] = {
  "Score",
  "Wins",
  "Levels", /* First three are numeric values. */
  "Name", /* Rest are string values. */
  "Date",
  "ShortDate" /* Last one is special handling string. */
};

const char *StockTextMessages(const char *MagicWord)
{
  if (strcasecmp(MagicWord, kMagicWordCopyright) == 0)
  {
    return
      "Nth Pong Wars for NABU is "
      "copyright 2026 by Alexander G. M. Smith, contact agmsmith@ncf.ca.  "
      "Started in February 2024, see the blog at "
      "https://web.ncf.ca/au829/WeekendReports/20240207/NthPongWarsBlog.html  "
      "Released under the GNU General Public License version 3.\n";
  }

  if (strcasecmp(MagicWord, kMagicWordVersion) == 0)
  {
    strcpy(g_TempBuffer, "Using D.J. Sures NABU-LIB, compiled with "
      "the Z88DK build system (SDCC compiler).  "
      "Compiled on " __DATE__ " at " __TIME__ ".  Free memory for ");
    AppendDecimalUInt16(gTileArraySize);
    strcat(g_TempBuffer, " game tiles.\n");
    return g_TempBuffer;
  }

  /* "ScoreNCumulative" displays the current cumulative scores for the specified
     player.  "ScoreNLastLevel" gets the score on the last level finished. */

  if (strncasecmp(MagicWord, "Score", 5) == 0)
  {
    uint8_t playerNumber = MagicWord[5] - '0';
    if (playerNumber <= 3)
    {
      bool valid = true;
      player_pointer pPlayer = g_player_array + playerNumber;
      uint16_t value = 0;
      if (strcasecmp(MagicWord + 6, "Cumulative") == 0)
        value = pPlayer->score_cumulative;
      else if (strcasecmp(MagicWord + 6, "LastLevel") == 0)
        value = pPlayer->score_last_level;
      else
        valid = false;

      if (valid)
      {
        WriteNDigitColourfulNumber(value, 5 /* digits */,
          g_TempBuffer, 80 + 11 * playerNumber);
        return g_TempBuffer;
      }
    }
  }

  /* "HighNzzz" gets the high score at index N (0 to 9).  Zzz is the high score
     field: "Score", "Name", "Date", "Wins", "Levels".   Uses the currently
     loaded high score table, or Local if none loaded. */

  if (strncasecmp(MagicWord, "High", 4) == 0)
  {
    uint8_t scoreIndex = MagicWord[4] - '0';
    if (scoreIndex <= 9)
    {
      /* Does the rest of the word after "HighN" have a known field name? */

      const char *pFieldInput = MagicWord + 5;
      uint8_t fieldIndex;
      for (fieldIndex = 0; fieldIndex < MAX_MAGIC_SCORE_WORDS; fieldIndex++)
      {
        if (strcasecmp(pFieldInput, sStockFieldNames[fieldIndex]) == 0)
          break;
      }
      if (fieldIndex < MAX_MAGIC_SCORE_WORDS) /* Found a known field name. */
      {
        high_score_pointer pTable = g_LoadedHighScores;
        if (pTable == NULL)
          pTable = g_LocalHighScores;
        high_score_pointer pScore = pTable + scoreIndex;

        uint8_t fontOffset = 0;
        uint8_t playerNumber = pScore->editable_by_player;
        if (playerNumber < MAX_PLAYERS)
          fontOffset = 80 + 11 * playerNumber;

        if (fieldIndex < MAX_MAGIC_SCORE_NUMERIC_NAME)
        {
          uint16_t value;
          if (fieldIndex == 0)
            value = pScore->score;
          else if (fieldIndex == 1)
            value = pScore->win_count;
          else
            value = pScore->level_count;

          WriteNDigitColourfulNumber(value,
            (fieldIndex == 0) ? 5 : 2 /* digits, zero for no leading zeroes */,
            g_TempBuffer, fontOffset);
        }
        else if (fieldIndex == MAX_MAGIC_SCORE_WORDS - 1) /* Short date last. */
        {
          /* Convert "yyyy.mm.dd hh:mm" to 6 characters or less, use "yymmdd"
             or if it is today's date use "hh:mm". */

          if (strncmp(g_CurrentScoreDateTime, pScore->date_of_score, 10) == 0)
          {
            strcpy(g_TempBuffer, pScore->date_of_score + 11); /* hh:mm part. */
          }
          else /* Use the yymmdd portion. */
          {
            char *pDest = g_TempBuffer;
            char *pSource = pScore->date_of_score + 2;
            uint8_t i;
            for (i = 3; i > 0; i--)
            {
              *pDest++ = *pSource++;
              *pDest++ = *pSource++;
              pSource++;
            }
            *pDest = 0;
          }
        }
        else /* A string type of field.  Just plain white text. */
        {
          if (fieldIndex == MAX_MAGIC_SCORE_NUMERIC_NAME) /* Player name? */
          {
            if (playerNumber < MAX_PLAYERS)
            {
              /* Score from an active player!  Move the player (acting as a
                 cursor sprite) to the start of the text on screen.  Uses the
                 current cursor position, as set by KeywordTextOnScreen()
                 before it called this function. */

              player_pointer pPlayer = g_player_array + playerNumber;
              pPlayer->starting_level_pixel_x =
                vdp_cursor.x * TILE_PIXEL_WIDTH + TILE_PIXEL_WIDTH / 2;
              pPlayer->starting_level_pixel_y =
                vdp_cursor.y * TILE_PIXEL_WIDTH + TILE_PIXEL_WIDTH / 2;
              pPlayer->name_cursor_index = 0; /* Start editing first letter. */
            }
            strcpy(g_TempBuffer, pScore->name);
          }
          else /* Only other string is the date. */
            strcpy(g_TempBuffer, pScore->date_of_score);
        }

        return g_TempBuffer;
      }
    }
  }

  return MagicWord;
}


/******************************************************************************
 * A group of functions for keeping track of high scores, stuck in the level.c
 * file so they can reuse the file handling system.
 */

/* Appends text for a score record to g_TempBuffer, followed by a new line.
*/
static void AppendHighScoreText(high_score_pointer pScore)
{
  COMPILER_VERIFY(MAX_LEVEL_NUMERIC_ARGUMENTS >= 3);
  uint8_t i;

  strcat(g_TempBuffer, pScore->name);
  strcat(g_TempBuffer, "\x09");

  sNumericArgumentsDecoded[0] = pScore->score;
  sNumericArgumentsDecoded[1] = pScore->win_count;
  sNumericArgumentsDecoded[2] = pScore->level_count;

  for (i = 0; i < 3; i++)
  {
    AppendDecimalUInt16(sNumericArgumentsDecoded[i]);
    strcat(g_TempBuffer, ",");
  }
  strcat(g_TempBuffer, pScore->date_of_score);
  strcat(g_TempBuffer, ",\n");
}


/* Reads a high score from the sLevelFileHandle file (a static variable in the
   levels.c file, thus the source code for this function is actually in
   levels.c so it can access it and the related utility functions).
   The format is:
   name in ASCII printable characters (0x20 to 0x7F), tab (0x09),
   score in base 10 ASCII digits, comma,
   win_count in base 10 ASCII digits, comma,
   level_count in base 10 ASCII digits, comma,
   score_date in format "yyyy.MM.dd HH:mm", comma,
   future other stuff ignored like IP address,
   line feed or NUL byte to mark end of record.
   Returns TRUE if it read something, FALSE at end of file.
   Note that editable_by_player is set to MAX_PLAYERS to turn off editing.
*/
static bool ReadHighScore(high_score_pointer pScore)
{
  pScore->editable_by_player = MAX_PLAYERS;

  if (!LevelReadWord(pScore->name, sizeof(pScore->name), 9 /* Tab char */))
    return false;

  if (!LevelReadNumericArguments(3))
    return false;
  pScore->score = sNumericArgumentsDecoded[0];
  pScore->win_count = sNumericArgumentsDecoded[1];
  pScore->level_count = sNumericArgumentsDecoded[2];

  if (!LevelReadWord(pScore->date_of_score, sizeof(pScore->date_of_score), ','))
    return false;

  LevelReadToStartOfNextLine(); /* Discard rest of future data fields. */
  return true;
}


/* Internal function to store the file name in pBuffer for reading or
   writing a given type of score.  Doesn't do a path, just the file name.
*/
static void BuildScoreFileName(high_score_table_type table_type, char *pBuffer)
{
  strcpy(pBuffer, "HIGH_SCORES_");
  strcat(pBuffer, g_TableTypeNames[table_type]);
  strcat(pBuffer, ".TXT");
}


/* Reads a high score table from the given data source (local file or global
   network server) into the specified table, replacing its contents.  Returns
   TRUE if something was read, FALSE if no data was read.
*/
bool ReadHighScoreTable(high_score_table_type table_type,
  high_score_record scoreTable[MAX_SCORE_TABLE_ENTRIES])
{
  /* Zero table in case we get an error while reading. */
  bzero(scoreTable, sizeof(high_score_record) * MAX_SCORE_TABLE_ENTRIES);

#ifdef NABU_H
  char fileName[80]; /* OpenDataFile overwrites g_TempBuffer; can't use it. */
  BuildScoreFileName(table_type, fileName);

  sLevelFileHandle = OpenDataFile(fileName, "", NULL /* No size needed */);
  SoundUpdateIfNeeded();
  if (sLevelFileHandle == BAD_FILE_HANDLE)
    return false;

  /* Set up our local file buffering system to be empty. */
  char levelBuffer[LEVEL_READ_BUFFER_SIZE]; /* On stack buffer for reading. */
  sLevelBuffer = levelBuffer;
  sLevelReadPosition = 0;
  sLevelWritePosition = 0;

  uint8_t iScore;
  for (iScore = 0; iScore < MAX_SCORE_TABLE_ENTRIES; iScore++, scoreTable++)
  {
    if (!ReadHighScore(scoreTable))
      break;
    SoundUpdateIfNeeded();
  }

  /* Close file, reset the static file buffered read variables for next time. */

  CloseDataFile(sLevelFileHandle);
  SoundUpdateIfNeeded();
  sLevelFileHandle = BAD_FILE_HANDLE;
  sLevelBuffer = NULL;
  return true;
#else /* Not NABU_H */
  return false;
#endif
}


/* Writes the given data to the data storage system implied by the high score
   type.  Local file for local scores, global server for other scores.  Returns
   FALSE if something went wrong.
*/
bool WriteHighScoreTable(high_score_table_type table_type,
  high_score_record scoreTable[MAX_SCORE_TABLE_ENTRIES])
{
#ifdef NABU_H
  FileHandleType fileID;
  strcpy(g_TempBuffer, "NTHPONG\\");
  BuildScoreFileName(table_type, g_TempBuffer + strlen(g_TempBuffer));
  fileID = rn_fileOpen(strlen(g_TempBuffer), g_TempBuffer,
    OPEN_FILE_FLAG_READWRITE, 0xff /* Use a new file handle */);
  SoundUpdateIfNeeded(); /* Each open attempt could take a while. */
  if (fileID == BAD_FILE_HANDLE)
  {
    DebugPrintString("Can't open \"");
    DebugPrintString(g_TempBuffer);
    DebugPrintString("\" for writing.\n");
    goto ErrorExit;
  }

  g_TempBuffer[0] = 0;
  uint8_t iScore;
  for (iScore = 0; iScore < MAX_SCORE_TABLE_ENTRIES; iScore++, scoreTable++)
    AppendHighScoreText(scoreTable);

  /* Huh, no fileHandleWrite functionality.  Need to use replace or append. */

  rn_fileHandleEmptyFile(fileID);
  SoundUpdateIfNeeded();
  rn_fileHandleAppend(fileID, 0 /* dataOffset */,
    strlen(g_TempBuffer), g_TempBuffer);
  SoundUpdateIfNeeded();
  rn_fileHandleClose(fileID);
  SoundUpdateIfNeeded();
  return true;
#endif /* NABU_H */

ErrorExit:
  return false;
}

