/******************************************************************************
 * Nth Pong Wars, soundscreen.h for doing portable sounds, music and screens.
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

#include "soundscreen.h"

#ifdef NABU_H
#define MAX_SOUND_CHANNELS 3 /* Just the sound effects ones, 0 to 2. */

static sound_type s_NowPlaying[MAX_SOUND_CHANNELS];
/* Keeps track of which channels are playing which sounds.  Set to SOUND_NULL
   when a channel has finished playing a sound effect. */

static const bool k_WhiteNoiseSound[SOUND_MAX] = {
  false, /* SOUND_NULL */
  true,  /* SOUND_HARVEST */
  false, /* SOUND_WALL_HIT */
  false, /* SOUND_TILE_HIT */
  false, /* SOUND_TILE_HIT_COPY */
  false, /* SOUND_PUP_WIDER */
  true, /* SOUND_PUP_BASH */
  false, /* SOUND_PUP_SOLID */
  false, /* SOUND_PUP_STOP */
  true, /* SOUND_PUP_FLY */
  false, /* SOUND_PUP_NORMAL */
  true,  /* SOUND_BALL_HIT */
};
/* Identifies which sound effects use the white noise generator, which will be
   limited to one particular channel for all white noise sounds and music.  The
   choice is up to the person composing the CHIPNSFX music files. */

static void *k_SoundTrackPointers[SOUND_MAX] = {
  NthEffectsSilence,
  NthEffectsHarvest,
  NthEffectsWallHit,
  NthEffectsTileHit,
  NthEffectsTileHitCopy, /* A copy so we can customise sound for dual plays. */
  NthEffectsPUPWider,
  NthEffectsPUPBash,
  NthEffectsPUPSolid,
  NthEffectsPUPStop,
  NthEffectsPUPFly,
  NthEffectsPUPNormal,
  NthEffectsBallOnBall,
};

const uint8_t g_TileOwnerToSoundID[OWNER_MAX] =
{
  SOUND_NULL, /* OWNER_EMPTY */
  SOUND_NULL, /* OWNER_PLAYER_1 */
  SOUND_NULL, /* OWNER_PLAYER_2 */
  SOUND_NULL, /* OWNER_PLAYER_3 */
  SOUND_NULL, /* OWNER_PLAYER_4 */
  SOUND_NULL, /* OWNER_WALL_INDESTRUCTIBLE */
  SOUND_NULL, /* OWNER_WALL_DESTRUCTIBLE_P1 */
  SOUND_NULL, /* OWNER_WALL_DESTRUCTIBLE_P2 */
  SOUND_NULL, /* OWNER_WALL_DESTRUCTIBLE_P3 */
  SOUND_NULL, /* OWNER_WALL_DESTRUCTIBLE_P4 */
  SOUND_PUP_NORMAL, /* OWNER_PUP_NORMAL */
  SOUND_PUP_STOP, /* OWNER_PUP_STOP */
  SOUND_PUP_FLY, /* OWNER_PUP_FLY */
  SOUND_PUP_WIDER, /* OWNER_PUP_WIDER */
  SOUND_PUP_BASH, /* OWNER_PUP_BASH_WALL */
  SOUND_PUP_SOLID, /* OWNER_PUP_SOLID */
};
#endif /* NABU_H */


uint8_t g_harvest_sound_threshold = 0;
/* Cut down on the number of times the harvest sound is played, using an
   adaptive scheme that keeps a running threshold going continuously.  If the
   player's harvest isn't big enough compared to other recent harvests, don't
   play a sound. */


/* Play a sound effect.  Given a player so we can customise sounds per player
   (usually with a different frequency / tone for each player).  Plays with
   priority based on the sound_id if the system can't play multiple sounds
   at once.
*/
void PlaySound(sound_type sound_id, player_pointer pPlayer)
{
  /* Skip harvest sound if it isn't as big as recent harvests. */

  if (sound_id == SOUND_HARVEST)
  {
    if (pPlayer->thrust_harvested <= g_harvest_sound_threshold)
      return; /* Not a big enough harvest to make a noise. */

    g_harvest_sound_threshold = pPlayer->thrust_harvested;
  }

#ifdef NABU_H
/* First see which channel should play the sound.  If it has white noise, it
   always goes in channel 2 (music is written with that rule too, due to a bug
   in the music player with white noise in channel 0 not restarting).  Else it
   goes in the next unused (quiet) or lower priority sound channel.  Then if
   the channel is playing a lower priority sound, start the new sound in that
   channel. */

  uint8_t channel;

  if (k_WhiteNoiseSound[sound_id])
  {
    if (s_NowPlaying[2] != SOUND_NULL && !CSFX_busy(2))
      s_NowPlaying[2] = SOUND_NULL;
    channel = 2;
  }
  else /* Tonal sound, can go in other channels. */
  {
    if (s_NowPlaying[0] != SOUND_NULL && !CSFX_busy(0))
      s_NowPlaying[0] = SOUND_NULL;
    if (s_NowPlaying[1] != SOUND_NULL && !CSFX_busy(1))
      s_NowPlaying[1] = SOUND_NULL;

    /* Use lowest priority channel. */

    if (s_NowPlaying[0] < s_NowPlaying[1])
      channel = 0;
    else
      channel = 1;
  }

  /* Can we play the sound?  Need the channel to be playing something with
     lower priority.  Equal makes for annoying repeated sounds, use a really
     short sound if you want that instead of bumping equal priority sounds. */

  if (s_NowPlaying[channel] < sound_id)
  {
    /* Some sounds have variations made by editing the sound data, so each
       player gets a slightly different sound.  Note that we don't change the
       sound data until the channel has finished playing.  Though if it is
       playing in two channels, this scheme may fail unless a copy of the data
       is used. */

    if (sound_id == SOUND_HARVEST)
    {
      /* Change noise frequency from $10 (high enough) to $FF (low). */
      NthEffectsHarvestPlayer[0] = pPlayer->player_array_index * 48 + 50;
    }
    else if (sound_id == SOUND_TILE_HIT)
    {
      /* Use a unique version of sound data for each channel, so we can play a
         customised version in each channel.  Then hack the pitch of the
         note to reflect the player hitting the tile.  Pitch is from
         0 (low, C-0) to 107=$6B (high, B#8), 12 notes per octave. */

      uint8_t pitch = pPlayer->player_array_index * 12 + 36;
      if (channel == 0)
      {
        sound_id = SOUND_TILE_HIT_COPY;
        NthEffectsTileHitCopyNote[0] = pitch;
      }
      else
      {
        NthEffectsTileHitNote[0] = pitch;
      }
    }

    CSFX_chan(channel, k_SoundTrackPointers[sound_id]);
    s_NowPlaying[channel] = sound_id;
  }
#endif /* NABU_H */
}


/* To avoid passing arguments on the stack, which is bulky on Z80.  Set by
   OpenDataFile() and persists until the next open.  Though the provided name
   strings may have vanished by then.  Also useful for generating error
   messages about higher level errors while loading. */
static const char *sSetUpFileNameBase;
static const char *sSetUpExtension; /* NULL or empty string if no extension. */

/* Utility function to set up the path name, returns length of the string. */
static uint8_t SetUpPathInTempBuffer(const char *prefix)
{
  strcpy(g_TempBuffer, prefix);
  strcat(g_TempBuffer, sSetUpFileNameBase);
  if (sSetUpExtension != NULL && sSetUpExtension[0] != 0)
  {
    strcat(g_TempBuffer, ".");
    strcat(g_TempBuffer, sSetUpExtension);
  }

#if 0
  /* Convert the whole pathname string to upper case. */

  char *pChar, letter;
  pChar = g_TempBuffer;
  while ((letter = *pChar) != 0)
  {
    *pChar++ = toupper(letter);
  }
#endif

  return strlen(g_TempBuffer);
}


/* Open a file for sequential reading, using the given file name.  If extension
   is specified (not NULL or empty), will append a period and the extension
   string to the file name.  Will look in various directories and online,
   returning the first one found.  Returns BAD_FILE_HANDLE if it wasn't found
   anywhere and prints a debug message.  If it was found, it sets the optional
   file size argument if it isn't NULL.  You should close the file when you've
   finished using it.  Uses g_TempBuffer.  For NABU, use upper case names.
*/
FileHandleType OpenDataFile(const char *fileNameBase, const char *extension,
  int32_t *pFileSize)
{
  FileHandleType fileID;
#ifdef NABU_H
  uint8_t nameLen;
#endif /* NABU_H */

  sSetUpFileNameBase = fileNameBase;
  sSetUpExtension = extension;

#ifdef NABU_H
  static const char * sPathsToTry[] = {
    /* First try the NTHPONG directory on the NABU Internet Adapter server.
       This is where the data files usually are.  Note that directory separator
       is a backslash since the adapter was written originally in Windows.
       Also it needs uppercase. */
    "NTHPONG\\",

    /* Try no directory, in case the user specified a full URL. */
    "",

    /* Try Alex's web server.  Hopefully the Internet Adapter will read it once
       and then cache it.  Need HTTP, not HTTPS.  Cache isn't that fast; it
       tries to read it each time the file is used to see if the file has
       changed, then uses the local cached data.  Even if the web server sends
       cache control headers saying it expires tomorrow. */
    "http://www.agmsmith.ca/NTHPONGWARS/",

    /* Try the mirror of Alex's web server. */
    "http://web.ncf.ca/au829/NTHPONGWARS/",

    /* End of list marker. */
    NULL
  };
  #define SNDSCR_PATH_WWW_INDEX 2
  /* Paths at this index and above are web site URLs, so we can skip the size
     test and go directly to trying to open the file (can't do that with local
     files since opening also creates an empty file).  Avoids an extra web
     server request/response cycle. */

  const char *pPath;
  uint8_t iPath = 0;
  while ((pPath = sPathsToTry[iPath++]) != NULL)
  {
    int32_t fileSize = 0;
    nameLen = SetUpPathInTempBuffer(pPath);
    if (iPath < SNDSCR_PATH_WWW_INDEX)
    {
      fileSize = rn_fileSize(nameLen, g_TempBuffer);
      if (fileSize <= 0)
        continue; /* File doesn't exist. */
    }
    fileID = rn_fileOpen(nameLen, g_TempBuffer, OPEN_FILE_FLAG_READONLY,
      0xff /* Use a new file handle */);
    SoundUpdateIfNeeded(); /* Each open attempt could take a while. */
    if (fileID != BAD_FILE_HANDLE)
    {
      if (pFileSize != NULL)
      {
        if (iPath >= SNDSCR_PATH_WWW_INDEX) /* Do need the file size, get it. */
          fileSize = rn_fileHandleSize(fileID);
        *pFileSize = fileSize;
      }
      return fileID;
    }
  }
#endif /* NABU_H */

  SetUpPathInTempBuffer(
    "Unable to load file from store directory or Alex's web sites, named \"");
  strcat(g_TempBuffer, "\".\n");
  DebugPrintString(g_TempBuffer);

  return BAD_FILE_HANDLE;
}


/* Undoes OpenDataFile.  Does nothing when given BAD_FILE_HANDLE.
*/
void CloseDataFile(FileHandleType fileHandle)
{
#ifdef NABU_H
  if (fileHandle != BAD_FILE_HANDLE)
    rn_fileHandleClose(fileHandle);
#endif /* NABU_H */
}


/* Starts the given piece of external music playing.  Assumes the sound library
   is initialised and a game loop (or screen loader) will update sound ticks.
   Will look for that file in several places, and may try a platform specific
   extension if you don't specify one.  "Silence" turns off background music
   and "Default" plays the built-in music designed for when the game is running
   (quieter, not too complex).  Returns true if successful.  If it returns
   false, it leaves whatever music was playing still playing.
*/
#ifdef NABU_H
#define MAX_MUSIC_BUFFER_SIZE 1500 /* Bigest ChipsNSfx song we can play, +1. */
uint8_t gLoadedMusic[MAX_MUSIC_BUFFER_SIZE];
#endif /* NABU_H */

bool PlayMusic(const char *FileName)
{
  if (strcasecmp(FileName, "Silence") == 0)
  {
#ifdef NABU_H
    CSFX_stop();
#endif /* NABU_H */
    return true;
  }

  if (strcasecmp(FileName, "Default") == 0)
  {
#ifdef NABU_H
    CSFX_start(NthMusic_a_z, false /* IsEffects */); /* Background music. */
#endif /* NABU_H */
    return true;
  }

  bool returnCode = false;

#ifdef NABU_H
  uint16_t amountRead;
  uint8_t fileID;

  fileID = OpenDataFile(FileName, "CHIPNSFX", NULL /* No size. */);
  if (fileID == BAD_FILE_HANDLE)
    goto ErrorExit;

  bzero(gLoadedMusic, MAX_MUSIC_BUFFER_SIZE); /* For easier debugging. */
  amountRead = rn_fileHandleReadSeq(fileID, gLoadedMusic,
    0 /* buffer offset */, MAX_MUSIC_BUFFER_SIZE);
  CloseDataFile(fileID);
  if (amountRead == 0 || amountRead >= MAX_MUSIC_BUFFER_SIZE)
    goto ErrorExit;

  CSFX_start(gLoadedMusic, false /* IsEffects */); /* Background music. */
  returnCode = true;

ErrorExit:
#endif /* NABU_H */

  return returnCode;
}


/* This is best called after every lengthy operation, like opening a file.
   We could do music updates in an interrupt, but that can be a bit tricky.
   Returns with vdpIsReady zero, for a little while.
*/
void SoundUpdateIfNeeded(void)
{
#ifdef NABU_H
  if (vdpIsReady) /* Enough time has gone by. */
  {
    CSFX_play(); /* Update sound hardware with current tune data. */
    vdpIsReady = 0; /* Do after, in case the sound update takes too long. */
  }
#endif /* NABU_H */
}


#ifdef NABU_H
/* Utility function to read AmountToCopy bytes from a file and write to the
   given VRAM address.  If Triplicate is TRUE then data is also written to
   VRAM address + 2K and VRAM address + 4K.  Uses g_TempBuffer, which can be
   smaller than the AmountToCopy.  Updates sound tick as needed so you can have
   music playing during loading (assuming the frame counter interrupt is
   working).  Returns FALSE if there wasn't enough data in the file.  TRUE if
   it succeeded.
*/
/* Optionally read less in each chunk for smoother sound, but slower load. */
/* #define MAX_COPY_TO_VRAM_READ_SIZE (TEMPBUFFER_LEN / 2) */
#define MAX_COPY_TO_VRAM_READ_SIZE TEMPBUFFER_LEN
COMPILER_VERIFY(TEMPBUFFER_LEN >= MAX_COPY_TO_VRAM_READ_SIZE);

static bool CopyFileToVRAM(uint16_t AmountToCopy, FileHandleType FileID,
  uint16_t VRAMAddress, bool Triplicate)
{
  uint16_t amountRemaining = AmountToCopy;
  uint16_t currentVRAM = VRAMAddress;

  while (amountRemaining != 0)
  {
    uint16_t amountToRead = amountRemaining;
    uint16_t amountRead;
    if (amountToRead > MAX_COPY_TO_VRAM_READ_SIZE)
      amountToRead = MAX_COPY_TO_VRAM_READ_SIZE;
    amountRead = rn_fileHandleReadSeq(FileID, g_TempBuffer,
      0 /* buffer offset */, amountToRead);
    SoundUpdateIfNeeded();
    if (amountRead == 0) /* End of file or a read error. */
      break;

    const char *bufferPntr = g_TempBuffer;
    uint16_t amountToWrite = amountRead;
    vdp_setWriteAddress(currentVRAM);
    while (amountToWrite-- != 0)
    {
      IO_VDPDATA = *bufferPntr++;
      nop(); nop(); nop(); /* Delay for slow hardware outside vertical blank. */
    }
    SoundUpdateIfNeeded();

    if (Triplicate)
    {
      bufferPntr = g_TempBuffer;
      amountToWrite = amountRead;
      vdp_setWriteAddress(currentVRAM + 2048);
      while (amountToWrite-- != 0)
      {
        IO_VDPDATA = *bufferPntr++;
        nop(); nop(); nop();
      }
      SoundUpdateIfNeeded();

      bufferPntr = g_TempBuffer;
      amountToWrite = amountRead;
      vdp_setWriteAddress(currentVRAM + 4096);
      while (amountToWrite-- != 0)
      {
        IO_VDPDATA = *bufferPntr++;
        nop(); nop(); nop();
      }
      SoundUpdateIfNeeded();
    }
    currentVRAM += amountRead;
    amountRemaining -= amountRead;
  }
  return (amountRemaining == 0); /* Success only if we read it all. */
}
#endif /* NABU_H */


#define RESET_SCREEN_TO_BLACK_AND_WHITE 1
#if RESET_SCREEN_TO_BLACK_AND_WHITE && defined(NABU_H)
/* Reset the colour table to just black and white, so that you can more clearly
   see the pattern data of the next screen while it is loading.  Assumes we are
   in the vBlank time where screen writes are fast.  This does make the loading
   very very slightly slower, so comment it out if needed.

   If whichThird is 1, 2 or 3 then only that third of the screen is reset.  Use
   zero to reset the whole screen.
*/
static void SetColoursToBlackAndWhite(uint8_t whichThird)
{
  uint8_t i;
  for (i = 0; i < 3; i++) /* Iterate over the thirds of the screen. */
  {
    if (whichThird != 0 && (whichThird - 1) != i)
      continue;
    vdp_setWriteAddress(_vdpColorTableAddr + i * 2048);

    uint8_t j = 8; /* Each third of a screen is 8 rows long. */
    do {
      uint8_t k = 0;
      do {
        IO_VDPDATA = 0xF1; /* White "on" pixels, black "off" pixels. */
      } while (++k != 0);
    } while (--j != 0);
  }
  SoundUpdateIfNeeded();
}
#endif


static void PrintMissingDataError(void)
{
  SetUpPathInTempBuffer("File is too small, named \"");
  strcat(g_TempBuffer, "\".\n");
  DebugPrintString(g_TempBuffer);
}


/* Read a character mapped screen picture from a file with that name, and stores
   it in video memory (which means the user sees it loading).  Preferably the
   file name includes an extension, though if it doesn't we will use the file
   size to determine what kind of file it is.  May modify the file name in
   place to convert ".NFUL[1-3]" into plain ".NFUL".

   The various kinds of file are:

   *.NSCR (NthPongWars SCReen) has text, fonts and sprites.  7KB long.  The
   original file is *.DAT created by ICVGM (a Windows tool), which gets
   assembled into a binary file.  Since we're running in graphics mode 2, the
   font needs to be triplicated for each third of the screen.

   *.NTWF (Nth Text With Font) has text, fonts.  It's just the first 5K of a
   .NSCR file, saving 2KB of load time.

   *.NCHR (Nth Characters) has just the characters making up the screen,
   assumes fonts are already loaded by a previous .NSCR or .NTWF load.  Thus it
   loads really quickly.  Can be generated by only using the first part of a
   binary file created by assembling output from ICVGM.

   *.NFUL Read a full screen bitmap (no usable fonts so printing text doesn't
   work) into video RAM.  Usually a *.NFUL file created by the Dithertron
   online tool.  https://8bitworkshop.com/dithertron/#sys=msx

   *.NFUL1 to *.NFUL3 Just read a one third slice of a .NFUL file and display
   it in that third of the screen.  Other two thirds of the screen (including
   fonts) aren't touched.

   Uses g_TempBuffer.  Returns TRUE if successful, FALSE (and prints a debug
   message) if it couldn't open the file or there isn't enough data in the
   file.
*/
bool LoadScreen(char *FileName)
{
  uint8_t fileID = BAD_FILE_HANDLE;
  bool returnCode = false;
  int32_t fileSize = 0;

#ifdef NABU_H
  /* Figure out which kind of file it is.  Extension is the first clue, file
     size is the second.  Hunt for the last period in the file name to find the
     extension.  Stop at a directory boundary (/ or \) since we don't care if
     the directory name has a period in it.  Watch out for empty string name. */

  enum FileTypesEnum {
    FT_NONE = 0,
    FT_NFUL,
    FT_NFUL1,
    FT_NFUL2,
    FT_NFUL3,
    FT_NSCR,
    FT_NTWF,
    FT_NCHR} fileType;

  char *pExtension = FileName + strlen(FileName);
  while (pExtension != FileName)
  {
    if (*pExtension == '.' || *pExtension == '/' || *pExtension == '\\')
      break;
    pExtension--;
  }

  fileType = FT_NONE;
  if (strncasecmp(pExtension, ".NFUL", 5) == 0)
  {
    char last_letter = pExtension[5];
    if (last_letter >= '1' && last_letter <= '3')
    {
      fileType = FT_NFUL1 + (last_letter - '1');

      /* Modify file extension in place to change .NFUL[1-3] to plain .NFUL */
      pExtension[5] = 0;
    }
    else
      fileType = FT_NFUL;
  }
  else if (strcasecmp(pExtension, ".NSCR") == 0)
    fileType = FT_NSCR;
  else if (strcasecmp(pExtension, ".NTWF") == 0)
    fileType = FT_NTWF;
  else if (strcasecmp(pExtension, ".NCHR") == 0)
    fileType = FT_NCHR;

  fileID = OpenDataFile(FileName, NULL /* No extension */, &fileSize);
  if (fileID == BAD_FILE_HANDLE)
    goto ErrorExit;

  /* If no known extension, use file size to determine the kind of picture. */

  if (fileType == FT_NONE)
  {
    if (fileSize < 6976)
      fileType = FT_NCHR; /* Usually .NCHR is 768 bytes. */
    else if (fileSize < 12288)
      fileType = FT_NSCR; /* Usually .NSCR is 6976 bytes. */
    else
      fileType = FT_NFUL; /* Usually .NFUL is 12288 bytes. */
  }

/* Turn off sprites, since they make the VDP too busy which causes it to ignore
   writes to memory at times which leads to corrupted screen loads. */

  vdp_waitVDPReadyInt();
  vdp_setWriteAddress(_vdpSpriteAttributeTableAddr);
  IO_VDPDATA = 0xD0;

  /* Reset colours to black and white, for picture types where we are loading
     colour data, so that it looks better as the pixels load.  Don't do it if
     we want to keep an existing font. */

#if RESET_SCREEN_TO_BLACK_AND_WHITE
  if (fileType != FT_NCHR)
  {
    SetColoursToBlackAndWhite(
      (fileType >= FT_NFUL1 && fileType <= FT_NFUL3)
        ? (fileType - FT_NFUL)
        : 0);
    vdp_waitVDPReadyInt();
  }
#endif

  /* Load name table. */

  if (fileType >= FT_NFUL && fileType <= FT_NFUL3)
  {
    /* Reset the name table(s) to the identity function for NFUL bitmaps,
       including just the one third slice for NFUL[1-3] variations. */

    uint8_t i;
    for (i = 0; i < 3; i++)
    {
      if (fileType == FT_NFUL || fileType == FT_NFUL1 + i)
      {
        vdp_setWriteAddress(_vdpPatternNameTableAddr + i * 256);

        uint8_t j = 0;
        do {
          IO_VDPDATA = j++;
        } while (j != 0);
      }
    }
    SoundUpdateIfNeeded();
  }
  else /* .NCHR, .NTWF and .NSCR have name table as the first thing in file. */
  {
    if (!CopyFileToVRAM(768, fileID, _vdpPatternNameTableAddr, false))
      goto ErrorMissingData;
  }

  /* Load pattern table and colours for the patterns.  NCHR doesn't have any.
     NSCR also has sprite data. */

  if (fileType == FT_NFUL)
  {
    /* Load tile patterns. */
    if (!CopyFileToVRAM(6144, fileID, _vdpPatternGeneratorTableAddr, false))
      goto ErrorMissingData;

    /* Load tile colours. */
    if (!CopyFileToVRAM(6144, fileID, _vdpColorTableAddr, false))
      goto ErrorMissingData;
  }
  else if (fileType >= FT_NFUL1 && fileType <= FT_NFUL3)
  {
    uint16_t third2K = 2048 * (fileType - FT_NFUL1);

    /* Load tile patterns.  Need to seek to the start of the one third slice. */

    rn_fileHandleSeek(fileID, third2K, RN_SEEK_SET);
    if (!CopyFileToVRAM(2048, fileID, _vdpPatternGeneratorTableAddr + third2K,
    false))
      goto ErrorMissingData;

    /* Load tile colours. */
    rn_fileHandleSeek(fileID, 6144 + third2K, RN_SEEK_SET);
    if (!CopyFileToVRAM(2048, fileID, _vdpColorTableAddr + third2K, false))
      goto ErrorMissingData;
  }
  else if (fileType == FT_NSCR || fileType == FT_NTWF)
  {
    /* Load tile patterns. */
    if (!CopyFileToVRAM(2048, fileID, _vdpPatternGeneratorTableAddr, true))
      goto ErrorMissingData;

    /* Load tile colours. */
    if (!CopyFileToVRAM(2048, fileID, _vdpColorTableAddr, true))
      goto ErrorMissingData;

    if (fileType == FT_NSCR) /* No sprites for .NTWF files, saves 2K data. */
    {
      /* Load sprite patterns. */
      if (!CopyFileToVRAM(2048, fileID, _vdpSpriteGeneratorTableAddr, false))
        goto ErrorMissingData;
    }
  }

  returnCode = true;
  goto ErrorExit;

ErrorMissingData:
  PrintMissingDataError();
#endif /* NABU_H */

ErrorExit:
  CloseDataFile(fileID);
  return returnCode;
}

