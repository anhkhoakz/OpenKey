//
//  Engine.cpp
//  OpenKey
//
//  Created by Tuyen on 1/18/19.
//  Copyright © 2019 Tuyen Mai. All rights reserved.
//
#include "Engine.h"
#include "Macro.h"
#include <algorithm>
#include <list>

static vector<Uint8> charKeyCode = {KEY_BACKQUOTE,
                                     KEY_1,
                                     KEY_2,
                                     KEY_3,
                                     KEY_4,
                                     KEY_5,
                                     KEY_6,
                                     KEY_7,
                                     KEY_8,
                                     KEY_9,
                                     KEY_0,
                                     KEY_MINUS,
                                     KEY_EQUALS,
                                     KEY_LEFT_BRACKET,
                                     KEY_RIGHT_BRACKET,
                                     KEY_BACK_SLASH,
                                     KEY_SEMICOLON,
                                     KEY_QUOTE,
                                     KEY_COMMA,
                                     KEY_DOT,
                                     KEY_SLASH};

static vector<Uint8> breakCode = {KEY_ESC,
                                   KEY_TAB,
                                   KEY_ENTER,
                                   KEY_RETURN,
                                   KEY_LEFT,
                                   KEY_RIGHT,
                                   KEY_DOWN,
                                   KEY_UP,
                                   KEY_COMMA,
                                   KEY_DOT,
                                   KEY_SLASH,
                                   KEY_SEMICOLON,
                                   KEY_QUOTE,
                                   KEY_BACK_SLASH,
                                   KEY_MINUS,
                                   KEY_EQUALS,
                                   KEY_BACKQUOTE,
                                   KEY_TAB
#if _WIN32
                                   ,
                                   VK_INSERT,
                                   VK_HOME,
                                   VK_END,
                                   VK_DELETE,
                                   VK_PRIOR,
                                   VK_NEXT,
                                   VK_SNAPSHOT,
                                   VK_PRINT,
                                   VK_SELECT,
                                   VK_HELP,
                                   VK_EXECUTE,
                                   VK_NUMLOCK,
                                   VK_SCROLL
#endif
};

static vector<Uint8> macroBreakCode = {
    KEY_RETURN, KEY_COMMA,      KEY_DOT,   KEY_SLASH, KEY_SEMICOLON,
    KEY_QUOTE,  KEY_BACK_SLASH, KEY_MINUS, KEY_EQUALS};

static Uint16 ProcessingChar[][11] = {
    {KEY_S, KEY_F, KEY_R, KEY_X, KEY_J, KEY_A, KEY_O, KEY_E, KEY_W, KEY_D,
     KEY_Z}, // Telex
    {KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_6, KEY_7, KEY_8, KEY_9,
     KEY_0}, // VNI
    {KEY_S, KEY_F, KEY_R, KEY_X, KEY_J, KEY_A, KEY_O, KEY_E, KEY_W, KEY_D,
     KEY_Z}, // Simple Telex 1
    {KEY_S, KEY_F, KEY_R, KEY_X, KEY_J, KEY_A, KEY_O, KEY_E, KEY_W, KEY_D,
     KEY_Z} // Simple Telex 2
};

#define IS_KEY_Z(key) (ProcessingChar[vInputType][10] == (key))
#define IS_KEY_D(key) (ProcessingChar[vInputType][9] == (key))
#define IS_KEY_W(key)                                                          \
  ((vInputType != vVNI)                                                        \
       ? ProcessingChar[vInputType][8] == (key)                                  \
       : (vInputType == vVNI ? (ProcessingChar[vInputType][8] == (key) ||        \
                                ProcessingChar[vInputType][7] == (key))          \
                             : false))
#define IS_KEY_DOUBLE(key)                                                     \
  ((vInputType != vVNI)                                                        \
       ? (ProcessingChar[vInputType][5] == (key) ||                              \
          ProcessingChar[vInputType][6] == (key) ||                              \
          ProcessingChar[vInputType][7] == (key))                                \
       : (vInputType == vVNI ? ProcessingChar[vInputType][6] == (key) : false))
#define IS_KEY_S(key) (ProcessingChar[vInputType][0] == (key))
#define IS_KEY_F(key) (ProcessingChar[vInputType][1] == (key))
#define IS_KEY_R(key) (ProcessingChar[vInputType][2] == (key))
#define IS_KEY_X(key) (ProcessingChar[vInputType][3] == (key))
#define IS_KEY_J(key) (ProcessingChar[vInputType][4] == (key))

#define IS_MARK_KEY(keyCode)                                                   \
  (((vInputType != vVNI) &&                                                    \
    ((keyCode) == KEY_S || (keyCode) == KEY_F || (keyCode) == KEY_R ||               \
     (keyCode) == KEY_J || (keyCode) == KEY_X)) ||                                 \
   (vInputType == vVNI &&                                                      \
    ((keyCode) == KEY_1 || (keyCode) == KEY_2 || (keyCode) == KEY_3 ||               \
     (keyCode) == KEY_5 || (keyCode) == KEY_4)))
#define IS_BRACKET_KEY(key)                                                    \
  ((key) == KEY_LEFT_BRACKET || (key) == KEY_RIGHT_BRACKET)

#define VSI vowelStartIndex
#define VEI vowelEndIndex
#define VWSM vowelWillSetMark
#define hBPC HookState.backspaceCount
#define hNCC HookState.newCharCount
#define hCode HookState.code
#define hExt HookState.extCode
#define hData HookState.charData
#define GET getCharacterCode
#define hMacroKey HookState.macroKey
#define hMacroData HookState.macroData

// Data to sendback to main program
vKeyHookState HookState;

// private data
/**
 * data structure of each element in TypingWord (Uint64)
 * first 2 byte is character code or key code.
 * bit 16: has caps or not
 * bit 17: has tone ^ or not
 * bit 18: has tone w or not
 * bit 19 - > 23: has mark or not (Sắc, huyền, hỏi, ngã, nặng)
 * bit 24: is standalone key? (w, [, ])
 * bit 25: is character code or keyboard code; 1: character code; 0: keycode
 */
static Uint32 TypingWord[MAX_BUFF];
static Byte _index = 0;
static vector<Uint32> longWordHelper; // save the word when _index >= MAX_BUFF
static list<vector<Uint32>>
    typingStates; // Aug 28th, 2019: typing helper, save long state of Typing
                   // word, can go back and modify the word
vector<Uint32> typingStatesData;

/**
 * Use for restore key if invalid word
 */
static Uint32 KeyStates[MAX_BUFF];
static Byte stateIndex = 0;

static bool tempDisableKey = false;
static int capsElem;
static int key;
static int markElem;
static bool isCorect = false;
static bool isChanged = false;
static Byte vowelCount = 0;
static Byte vowelStartIndex = 0;
static Byte vowelEndIndex = 0;
static Byte vowelWillSetMark = 0;
static int i, ii, iii;
static int j;
static int k, kk;
static int l;
static bool isRestoredW;
static Uint16 keyForAEO;
static bool isCheckedGrammar;
static bool isCaps = false;
static int spaceCount = 0;           // add: July 30th, 2019
static bool hasHandledMacro = false; // for macro flag August 9th, 2019
static Byte upperCaseStatus =
    0; // for Write upper case for the first letter; 2: will upper case
static bool isCharKeyCode;
static vector<Uint32> specialChar;
static bool useSpellCheckingBefore;
static bool hasHandleQuickConsonant;
static bool willTempOffEngine = false;

// function prototype
void findAndCalculateVowel(const bool &forGrammar = false);
void insertMark(const Uint32 &markMask, const bool &canModifyFlag = true);

static std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> converter;
wstring utf8ToWideString(const string &str) {
  return converter.from_bytes(str.c_str());
}

string wideStringToUtf8(const wstring &str) {
  return converter.to_bytes(str.c_str());
}

void *vKeyInit() {
  _index = 0;
  stateIndex = 0;
  useSpellCheckingBefore = vCheckSpelling;
  typingStatesData.clear();
  typingStates.clear();
  longWordHelper.clear();
  return &HookState;
}

bool isWordBreak(const vKeyEvent &event, const vKeyEventState &state,
                 const Uint16 &data) {
  if (event == vKeyEvent::Mouse)
    return true;
  for (i = 0; i < breakCode.size(); i++) {
    if (breakCode[i] == data) {
      return true;
    }
  }
  return false;
}

bool isMacroBreakCode(const int &data) {
  for (i = 0; i < macroBreakCode.size(); i++) {
    if (macroBreakCode[i] == data) {
      return true;
    }
  }
  return false;
}

void setKeyData(const Byte &index, const Uint16 &keyCode, const bool &isCaps) {
  if (index < 0 || index >= MAX_BUFF)
    return;
  TypingWord[index] = keyCode | (isCaps ? CAPS_MASK : 0);
}

bool spellingOK = false;
bool spellingFlag = false;
bool spellingVowelOK = false;
Byte spellingEndIndex = 0;

void checkSpelling(const bool &forceCheckVowel = false) {
  spellingOK = false;
  spellingVowelOK = true;
  spellingEndIndex = _index;

  if (_index > 0 && CHR(_index - 1) == KEY_RIGHT_BRACKET) {
    spellingEndIndex = _index - 1;
  }

  if (spellingEndIndex > 0) {
    j = 0;
    // Check first consonant
    if (IS_CONSONANT(CHR(0))) {
      for (i = 0; i < consonantTable.size(); i++) {
        spellingFlag = false;
        if (spellingEndIndex < consonantTable[i].size())
          spellingFlag = true;
        for (j = 0; j < consonantTable[i].size(); j++) {
          if (spellingEndIndex > j &&
              (consonantTable[i][j] &
               ~(vQuickStartConsonant ? END_CONSONANT_MASK : 0)) != CHR(j) &&
              (consonantTable[i][j] &
               ~(vAllowConsonantZFWJ ? CONSONANT_ALLOW_MASK : 0)) != CHR(j)) {
            spellingFlag = true;
            break;
          }
        }
        if (spellingFlag)
          continue;

        break;
      }
    }

    if (j == spellingEndIndex) { // for "d" case
      spellingOK = true;
    }

    // check next vowel
    k = j;
    VSI = k;
    // August 23rd, 2019: fix case "que't"
    if (CHR(VSI) == KEY_U && k > 0 && k < spellingEndIndex - 1 &&
        CHR(VSI - 1) == KEY_Q) {
      k = k + 1;
      j = k;
      VSI = k;
    } else if (_index >= 2 && CHR(0) == KEY_G && CHR(1) == KEY_I &&
               IS_CONSONANT(CHR(2))) {
      VSI = k = j = 1; // Sep 28th: fix gìn
    }
    for (l = 0; l < 3; l++) {
      if (k < spellingEndIndex && !IS_CONSONANT(CHR(k))) {
        k++;
        VEI = k;
      }
    }
    if (k > j) { // has vowel,
      spellingVowelOK = false;
      // check correct combined vowel
      if (k - j > 1 && forceCheckVowel) {
        vector<vector<Uint32>> &vowelSet = vowelCombine[CHR(j)];
        for (l = 0; l < vowelSet.size(); l++) {
          spellingFlag = false;
          for (ii = 1; ii < vowelSet[l].size(); ii++) {
            if (j + ii - 1 < spellingEndIndex &&
                vowelSet[l][ii] !=
                    ((CHR(j + ii - 1) | (TypingWord[j + ii - 1] & TONEW_MASK) |
                      (TypingWord[j + ii - 1] & TONE_MASK)))) {
              spellingFlag = true;
              break;
            }
          }
          if (spellingFlag || (k < spellingEndIndex && !vowelSet[l][0]) ||
              (j + ii - 1 < spellingEndIndex &&
               !IS_CONSONANT(CHR(j + ii - 1))))
            continue;

          spellingVowelOK = true;
          break;
        }
      } else if (!IS_CONSONANT(CHR(j))) {
        spellingVowelOK = true;
      }

      // continue check last consonant
      for (ii = 0; ii < endConsonantTable.size(); ii++) {
        spellingFlag = false;

        for (j = 0; j < endConsonantTable[ii].size(); j++) {
          if (spellingEndIndex > k + j &&
              (endConsonantTable[ii][j] &
               ~(vQuickEndConsonant ? END_CONSONANT_MASK : 0)) != CHR(k + j)) {
            spellingFlag = true;
            break;
          }
        }
        if (spellingFlag)
          continue;

        if (k + j >= spellingEndIndex) {
          spellingOK = true;
          break;
        }
      }

      // limit: end consonant "ch", "t" can not use with "~", "`", "?"
      if (spellingOK) {
        if (_index >= 3 && CHR(_index - 1) == KEY_H &&
            CHR(_index - 2) == KEY_C &&
            !((TypingWord[_index - 3] & MARK1_MASK) ||
              (TypingWord[_index - 3] & MARK5_MASK) ||
              !(TypingWord[_index - 3] & MARK_MASK))) {
          spellingOK = false;
        } else if (_index >= 2 && CHR(_index - 1) == KEY_T &&
                   !((TypingWord[_index - 2] & MARK1_MASK) ||
                     (TypingWord[_index - 2] & MARK5_MASK) ||
                     !(TypingWord[_index - 2] & MARK_MASK))) {
          spellingOK = false;
        }
      }
    }
  } else {
    spellingOK = true;
  }
  tempDisableKey = !(spellingOK && spellingVowelOK);

  // cout<<"spelling vowel: "<<(_spellingVowelOK ? "OK": "Err")<<endl;
  // cout<<"spelling: "<<(_spellingOK ? "OK": "Err")<<endl<<endl;
}

void checkGrammar(const int &deltaBackSpace) {
  if (_index <= 1 || _index >= MAX_BUFF)
    return;

  findAndCalculateVowel(true);
  if (vowelCount == 0)
    return;

  isCheckedGrammar = false;

  l = VSI;

  // if N key for case: "thuơn", "ưoi", "ưom", "ưoc"
  if (_index >= 3) {
    for (i = _index - 1; i >= 0; i--) {
      if (CHR(i) == KEY_N || CHR(i) == KEY_C || CHR(i) == KEY_I ||
          CHR(i) == KEY_M || CHR(i) == KEY_P || CHR(i) == KEY_T) {
        if (i - 2 >= 0 && CHR(i - 1) == KEY_O && CHR(i - 2) == KEY_U) {
          if ((TypingWord[i - 1] & TONEW_MASK) ^
              (TypingWord[i - 2] & TONEW_MASK)) {
            TypingWord[i - 2] |= TONEW_MASK;
            TypingWord[i - 1] |= TONEW_MASK;
            isCheckedGrammar = true;
            break;
          }
        }
      }
    }
  }

  // check mark
  if (_index >= 2) {
    for (i = l; i <= VEI; i++) {
      if (TypingWord[i] & MARK_MASK) {
        Uint32 mark = TypingWord[i] & MARK_MASK;
        TypingWord[i] &= ~MARK_MASK;
        insertMark(mark, false);
        if (i != vowelWillSetMark)
          isCheckedGrammar = true;
        break;
      }
    }
  }

  // re-arrange data to sendback
  if (isCheckedGrammar) {
    if (hCode == vDoNothing)
      hCode = vWillProcess;
    hBPC = 0;

    for (i = _index - 1; i >= l; i--) {
      hBPC++;
      hData[_index - 1 - i] = GET(TypingWord[i]);
    }
    hNCC = hBPC;
    hBPC += deltaBackSpace;
    hExt = 4;
  }
}

void insertKey(const Uint16 &keyCode, const bool &isCaps,
               const bool &isCheckSpelling = true) {
  if (_index >= MAX_BUFF) {
    longWordHelper.push_back(TypingWord[0]); // save long word
    // left shift
    for (iii = 0; iii < MAX_BUFF - 1; iii++) {
      TypingWord[iii] = TypingWord[iii + 1];
    }
    setKeyData(_index - 1, keyCode, isCaps);
  } else {
    setKeyData(_index++, keyCode, isCaps);
  }

  if (vCheckSpelling && isCheckSpelling)
    checkSpelling();

  // allow d after consonant
  if (keyCode == KEY_D && _index - 2 >= 0 && IS_CONSONANT(CHR(_index - 2)))
    tempDisableKey = false;
}

void insertState(const Uint16 &keyCode, const bool &isCaps) {
  if (stateIndex >= MAX_BUFF) {
    // left shift
    for (iii = 0; iii < MAX_BUFF - 1; iii++) {
      KeyStates[iii] = KeyStates[iii + 1];
    }
    KeyStates[stateIndex - 1] = keyCode | (isCaps ? CAPS_MASK : 0);
  } else {
    KeyStates[stateIndex++] = keyCode | (isCaps ? CAPS_MASK : 0);
  }
}

void saveWord() {
  // save word history
  if (hCode != vReplaceMaro) {
    if (_index > 0) {
      if (longWordHelper.size() > 0) { // save long word first
        typingStatesData.clear();
        for (i = 0; i < longWordHelper.size(); i++) {
          if (i != 0 && i % MAX_BUFF == 0) { // save if overflow
            typingStates.push_back(typingStatesData);
            typingStatesData.clear();
          }
          typingStatesData.push_back(longWordHelper[i]);
        }
        typingStates.push_back(typingStatesData);
        longWordHelper.clear();
      }

      // save current word
      typingStatesData.clear();
      for (i = 0; i < _index; i++) {
        typingStatesData.push_back(TypingWord[i]);
      }
      typingStates.push_back(typingStatesData);
    }
  } else { // save macro words
    typingStatesData.clear();
    for (i = 0; i < hMacroData.size(); i++) {
      if (i != 0 && i % MAX_BUFF == 0) { // break if overflow
        typingStates.push_back(typingStatesData);
        typingStatesData.clear();
      }
      typingStatesData.push_back(hMacroData[i]);
    }
    typingStates.push_back(typingStatesData);
  }
}

void saveWord(const Uint32 &keyCode, const int &count) {
  typingStatesData.clear();
  for (i = 0; i < count; i++) {
    typingStatesData.push_back(keyCode);
  }
  typingStates.push_back(typingStatesData);
}

void saveSpecialChar() {
  typingStatesData.clear();
  for (i = 0; i < specialChar.size(); i++) {
    typingStatesData.push_back(specialChar[i]);
  }
  typingStates.push_back(typingStatesData);
  specialChar.clear();
}

void restoreLastTypingState() {
  if (typingStates.size() > 0) {
    typingStatesData = typingStates.back();
    typingStates.pop_back();
    if (typingStatesData.size() > 0) {
      if (typingStatesData[0] == KEY_SPACE) {
        spaceCount = (int)typingStatesData.size();
        _index = 0;
      } else if (std::find(charKeyCode.begin(), charKeyCode.end(),
                           (Uint16)typingStatesData[0]) !=
                 charKeyCode.end()) {
        _index = 0;
        specialChar = typingStatesData;
        checkSpelling();
      } else {
        for (i = 0; i < typingStatesData.size(); i++) {
          TypingWord[i] = typingStatesData[i];
        }
        _index = (Byte)typingStatesData.size();
      }
    }
  }
}

void startNewSession() {
  _index = 0;
  hBPC = 0;
  hNCC = 0;
  tempDisableKey = false;
  stateIndex = 0;
  hasHandledMacro = false;
  hasHandleQuickConsonant = false;
  longWordHelper.clear();
}

void checkCorrectVowel(vector<vector<Uint16>> &charset, int &i, int &k,
                       const Uint16 &markKey) {
  // ignore "qu" case
  if (_index >= 2 && CHR(_index - 1) == KEY_U && CHR(_index - 2) == KEY_Q) {
    isCorect = false;
    return;
  }
  k = _index - 1;
  for (j = (int)charset[i].size() - 1; j >= 0; j--) {
    if ((charset[i][j] & ~(vQuickEndConsonant ? END_CONSONANT_MASK : 0)) !=
        CHR(k)) {
      isCorect = false;
      return;
    }
    k--;
    if (k < 0)
      break;
  }

  // limit mark for end consonant: "C", "T"
  if (isCorect && charset[i].size() > 1 &&
      (IS_KEY_F(markKey) || IS_KEY_X(markKey) || IS_KEY_R(markKey))) {
    if (charset[i][1] == KEY_C || charset[i][1] == KEY_T) {
      isCorect = false;
    } else if (charset[i].size() > 2 && (charset[i][2] == KEY_T)) {
      isCorect = false;
    }
  }

  if (isCorect && k >= 0) {
    if (CHR(k) == CHR(k + 1)) {
      isCorect = false;
    }
  }
}

Uint32 getCharacterCode(const Uint32 &data) {
  capsElem = (data & CAPS_MASK) ? 0 : 1;
  key = data & CHAR_MASK;
  if (data & MARK_MASK) { // has mark
    markElem = -2;
    switch (data & MARK_MASK) {
    case MARK1_MASK:
      markElem = 0;
      break;
    case MARK2_MASK:
      markElem = 2;
      break;
    case MARK3_MASK:
      markElem = 4;
      break;
    case MARK4_MASK:
      markElem = 6;
      break;
    case MARK5_MASK:
      markElem = 8;
      break;
    }
    markElem += capsElem;

    switch (key) {
    case KEY_A:
    case KEY_O:
    case KEY_U:
    case KEY_E:
      if ((data & TONE_MASK) == 0 && (data & TONEW_MASK) == 0)
        markElem += 4;
      break;
    }

    if (data & TONE_MASK) {
      key |= TONE_MASK;
    } else if (data & TONEW_MASK) {
      key |= TONEW_MASK;
    }
    if (codeTable[vCodeTable].find(key) == codeTable[vCodeTable].end())
      return data; // not found

    return codeTable[vCodeTable][key][markElem] | CHAR_CODE_MASK;
  } else { // doesn't has mark
    if (codeTable[vCodeTable].find(key) == codeTable[vCodeTable].end())
      return data; // not found

    if (data & TONE_MASK) {
      return codeTable[vCodeTable][key][capsElem] | CHAR_CODE_MASK;
    } else if (data & TONEW_MASK) {
      return codeTable[vCodeTable][key][capsElem + 2] | CHAR_CODE_MASK;
    } else {
      return data; // not found
    }
  }

  return 0;
}

void findAndCalculateVowel(const bool &forGrammar) {
  vowelCount = 0;
  VSI = VEI = 0;
  for (iii = _index - 1; iii >= 0; iii--) {
    if (IS_CONSONANT(CHR(iii))) {
      if (vowelCount > 0)
        break;
    } else { // is vowel
      if (vowelCount == 0)
        VEI = iii;
      if (!forGrammar) {
        if ((iii - 1 >= 0 && (CHR(iii) == KEY_I && CHR(iii - 1) == KEY_G)) ||
            (iii - 1 >= 0 && (CHR(iii) == KEY_U && CHR(iii - 1) == KEY_Q))) {
          break;
        }
      }
      VSI = iii;
      vowelCount++;
    }
  }
  // August 26th, 2019: don't count "u" at "q u" as a vowel
  if (VSI - 1 >= 0 && CHR(VSI) == KEY_U && CHR(VSI - 1) == KEY_Q) {
    VSI++;
    vowelCount--;
  }
}

void removeMark() {
  findAndCalculateVowel(true);
  isChanged = false;
  if (_index > 0) {
    for (i = VSI; i <= VEI; i++) {
      if (TypingWord[i] & MARK_MASK) {
        TypingWord[i] &= ~MARK_MASK;
        isChanged = true;
      }
    }
  }
  if (isChanged) {
    hCode = vWillProcess;
    hBPC = 0;

    for (i = _index - 1; i >= VSI; i--) {
      hBPC++;
      hData[_index - 1 - i] = GET(TypingWord[i]);
    }
    hNCC = hBPC;
  } else {
    hCode = vDoNothing;
  }
}

bool canHasEndConsonant() {
  vector<vector<Uint32>> &vo = vowelCombine[CHR(VSI)];
  for (ii = 0; ii < vo.size(); ii++) {
    kk = VSI;
    for (iii = 1; iii < vo[ii].size(); iii++) {
      if (kk > VEI || ((CHR(kk) | (TypingWord[kk] & TONE_MASK) |
                        (TypingWord[kk] & TONEW_MASK)) != vo[ii][iii])) {
        break;
      }
      kk++;
    }
    if (iii >= vo[ii].size()) {
      return vo[ii][0] == 1;
    }
  }
  return false;
}

void handleModernMark() {
  // default
  VWSM = VEI;
  hBPC = (_index - VEI);

  // rule 2
  if (vowelCount == 3 &&
      ((CHR(VSI) == KEY_O && CHR(VSI + 1) == KEY_A && CHR(VSI + 2) == KEY_I) ||
       (CHR(VSI) == KEY_U && CHR(VSI + 1) == KEY_Y && CHR(VSI + 2) == KEY_U) ||
       (CHR(VSI) == KEY_O && CHR(VSI + 1) == KEY_E && CHR(VSI + 2) == KEY_O) ||
       (CHR(VSI) == KEY_U && CHR(VSI + 1) == KEY_Y && CHR(VSI + 2) == KEY_A))) {
    VWSM = VSI + 1;
    hBPC = _index - VWSM;
  } else if ((CHR(VSI) == KEY_O && CHR(VSI + 1) == KEY_I) ||
             (CHR(VSI) == KEY_A && CHR(VSI + 1) == KEY_I) ||
             (CHR(VSI) == KEY_U && CHR(VSI + 1) == KEY_I)) {

    VWSM = VSI;
    hBPC = _index - VWSM;
  } else if (CHR(VEI - 1) == KEY_A && CHR(VEI) == KEY_Y) {
    VWSM = VEI - 1;
    hBPC = (_index - VEI) + 1;
  } else if (CHR(VSI) == KEY_U && CHR(VSI + 1) == KEY_O) {
    VWSM = VSI + 1;
    hBPC = _index - VWSM;
  } else if (CHR(VSI + 1) == KEY_O || CHR(VSI + 1) == KEY_U) {
    VWSM = VEI - 1;
    hBPC = (_index - VEI) + 1;
  } else if (CHR(VSI) == KEY_O || CHR(VSI) == KEY_U) {
    VWSM = VEI;
    hBPC = (_index - VEI);
  }

  // rule 3.1
  if ((CHR(VSI) == KEY_I && (TypingWord[VSI + 1] & (KEY_E | TONE_MASK))) ||
      (CHR(VSI) == KEY_Y && (TypingWord[VSI + 1] & (KEY_E | TONE_MASK))) ||
      (CHR(VSI) == KEY_U && (TypingWord[VSI + 1] == (KEY_O | TONE_MASK))) ||
      ((TypingWord[VSI] == (KEY_U | TONEW_MASK)) &&
       (TypingWord[VSI + 1] == (KEY_O | TONEW_MASK)))) {

    if (VSI + 2 < _index) {
      if (CHR(VSI + 2) == KEY_P || CHR(VSI + 2) == KEY_T ||
          CHR(VSI + 2) == KEY_M || CHR(VSI + 2) == KEY_N ||
          CHR(VSI + 2) == KEY_O || CHR(VSI + 2) == KEY_U ||
          CHR(VSI + 2) == KEY_I || CHR(VSI + 2) == KEY_C ||
          (VSI + 3 < _index && CHR(VSI + 2) == KEY_C &&
           CHR(VSI + 2) == KEY_H) ||
          (VSI + 3 < _index && CHR(VSI + 2) == KEY_N &&
           CHR(VSI + 2) == KEY_H) ||
          (VSI + 3 < _index && CHR(VSI + 2) == KEY_N &&
           CHR(VSI + 2) == KEY_G)) {

        VWSM = VSI + 1;
        hBPC = _index - VWSM;
      } else {
        VWSM = VSI;
        hBPC = _index - VWSM;
      }
    } else {
      VWSM = VSI;
      hBPC = _index - VWSM;
    }
  }
  // rule 3.2
  else if ((CHR(VSI) == KEY_I && (CHR(VSI) == KEY_A)) ||
           (CHR(VSI) == KEY_Y && (CHR(VSI) == KEY_A)) ||
           (CHR(VSI) == KEY_U && (CHR(VSI) == KEY_A)) ||
           (CHR(VSI) == KEY_U &&
            (TypingWord[VSI + 1] == (KEY_U | TONEW_MASK)))) {

    VWSM = VSI;
    hBPC = _index - VWSM;
  }

  // rule 4
  if (vowelCount == 2) {
    if (((CHR(VSI) == KEY_I) && (CHR(VSI + 1) == KEY_A)) ||
        ((CHR(VSI) == KEY_I) && (CHR(VSI + 1) == KEY_U)) ||
        ((CHR(VSI) == KEY_I) && (CHR(VSI + 1) == KEY_O))) {

      if (VSI == 0 || (CHR(VSI - 1) != KEY_G)) { // dont have G
        VWSM = VSI;
        hBPC = _index - VWSM;
      } else {
        VWSM = VSI + 1;
        hBPC = _index - VWSM;
      }
    } else if ((CHR(VSI) == KEY_U) && (CHR(VSI + 1) == KEY_A)) {
      if (VSI == 0 || (CHR(VSI - 1) != KEY_Q)) { // dont have Q
        if (VEI + 1 >= _index || !canHasEndConsonant()) {
          VWSM = VSI;
          hBPC = _index - VWSM;
        }
      } else {
        VWSM = VSI + 1;
        hBPC = _index - VWSM;
      }
    } else if ((CHR(VSI) == KEY_O) && (CHR(VSI + 1) == KEY_O)) { // thoong
      VWSM = VEI;
      hBPC = _index - VWSM;
    }
  }
}

void handleOldMark() {
  // default
  if (vowelCount == 0 && CHR(VEI) == KEY_I)
    VWSM = VEI;
  else
    VWSM = VSI;
  hBPC = (_index - VWSM);

  // rule 2
  if (vowelCount == 3 || (VEI + 1 < _index && IS_CONSONANT(CHR(VEI + 1)) &&
                          canHasEndConsonant())) {
    VWSM = VSI + 1;
    hBPC = _index - VWSM;
  }

  // rule 3
  for (ii = VSI; ii <= VEI; ii++) {
    if ((CHR(ii) == KEY_E && TypingWord[ii] & TONE_MASK) ||
        (CHR(ii) == KEY_O && TypingWord[ii] & TONEW_MASK)) {
      VWSM = ii;
      hBPC = _index - VWSM;
      break;
    }
  }

  hNCC = hBPC;
}

void insertMark(const Uint32 &markMask, const bool &canModifyFlag) {
  vowelCount = 0;

  if (canModifyFlag)
    hCode = vWillProcess;
  hBPC = hNCC = 0;

  findAndCalculateVowel();
  VWSM = 0;

  // detect mark position
  if (vowelCount == 1) {
    VWSM = VEI;
    hBPC = (_index - VEI);
  } else { // vowel = 2 or 3
    if (vUseModernOrthography == 0)
      handleOldMark();
    else
      handleModernMark();
    if (TypingWord[VEI] & TONE_MASK || TypingWord[VEI] & TONEW_MASK)
      vowelWillSetMark = VEI;
  }

  // send data
  kk = _index - 1 - VSI;
  // if duplicate same mark -> restore
  if (TypingWord[VWSM] & markMask) {

    TypingWord[VWSM] &= ~MARK_MASK;
    if (canModifyFlag)
      hCode = vRestore;
    for (ii = VSI; ii < _index; ii++) {
      TypingWord[ii] &= ~MARK_MASK;
      hData[kk--] = GET(TypingWord[ii]);
    }
    //_index = 0;
    tempDisableKey = true;
  } else {
    // remove other mark
    TypingWord[VWSM] &= ~MARK_MASK;

    // add mark
    TypingWord[VWSM] |= markMask;
    for (ii = VSI; ii < _index; ii++) {
      if (ii != VWSM) { // remove mark for other vowel
        TypingWord[ii] &= ~MARK_MASK;
      }
      hData[kk--] = GET(TypingWord[ii]);
    }

    hBPC = _index - VSI;
  }
  hNCC = hBPC;
}

void insertD(const Uint16 &data, const bool &isCaps) {
  hCode = vWillProcess;
  hBPC = 0;
  for (ii = _index - 1; ii >= 0; ii--) {
    hBPC++;
    if (CHR(ii) == KEY_D) { // reverse unicode char
      if (TypingWord[ii] & TONE_MASK) {
        // restore and disable temporary
        hCode = vRestore;
        TypingWord[ii] &= ~TONE_MASK;
        hData[_index - 1 - ii] = TypingWord[ii];
        tempDisableKey = true;
        break;
      } else {
        TypingWord[ii] |= TONE_MASK;
        hData[_index - 1 - ii] = GET(TypingWord[ii]);
      }
      break;
    } else { // preresent old char
      hData[_index - 1 - ii] = GET(TypingWord[ii]);
    }
  }
  hNCC = hBPC;
}

void insertAOE(const Uint16 &data, const bool &isCaps) {
  findAndCalculateVowel();

  // remove W tone
  for (ii = VSI; ii <= VEI; ii++) {
    TypingWord[ii] &= ~TONEW_MASK;
  }

  hCode = vWillProcess;
  hBPC = 0;

  for (ii = _index - 1; ii >= 0; ii--) {
    hBPC++;
    if (CHR(ii) == data) { // reverse unicode char
      if (TypingWord[ii] & TONE_MASK) {
        // restore and disable temporary
        hCode = vRestore;
        TypingWord[ii] &= ~TONE_MASK;
        hData[_index - 1 - ii] = TypingWord[ii];
        //_index = 0;
        if (data != KEY_O) // case thoòng
          tempDisableKey = true;
        break;
      } else {
        TypingWord[ii] |= TONE_MASK;
        if (!IS_KEY_D(data))
          TypingWord[ii] &= ~TONEW_MASK;
        hData[_index - 1 - ii] = GET(TypingWord[ii]);
      }
      break;
    } else { // preresent old char
      hData[_index - 1 - ii] = GET(TypingWord[ii]);
    }
  }
  hNCC = hBPC;
}

void insertW(const Uint16 &data, const bool &isCaps) {
  isRestoredW = false;

  findAndCalculateVowel();

  // remove ^ tone
  for (ii = VSI; ii <= VEI; ii++) {
    TypingWord[ii] &= ~TONE_MASK;
  }

  if (vowelCount > 1) {
    hBPC = _index - VSI;
    hNCC = hBPC;

    if (((TypingWord[VSI] & TONEW_MASK) &&
         (TypingWord[VSI + 1] & TONEW_MASK)) ||
        ((TypingWord[VSI] & TONEW_MASK) && CHR(VSI + 1) == KEY_I) ||
        ((TypingWord[VSI] & TONEW_MASK) && CHR(VSI + 1) == KEY_A)) {
      // restore and disable temporary
      hCode = vRestore;

      for (ii = VSI; ii < _index; ii++) {
        TypingWord[ii] &= ~TONEW_MASK;
        hData[_index - 1 - ii] = GET(TypingWord[ii]) & ~STANDALONE_MASK;
      }
      isRestoredW = true;
      tempDisableKey = true;
    } else {
      hCode = vWillProcess;

      if ((CHR(VSI) == KEY_U && CHR(VSI + 1) == KEY_O)) {
        if (VSI - 2 >= 0 && TypingWord[VSI - 2] == KEY_T &&
            TypingWord[VSI - 1] == KEY_H) {
          TypingWord[VSI + 1] |= TONEW_MASK;
          if (VSI + 2 < _index && CHR(VSI + 2) == KEY_N) {
            TypingWord[VSI] |= TONEW_MASK;
          }
        } else if (VSI - 1 >= 0 && TypingWord[VSI - 1] == KEY_Q) {
          TypingWord[VSI + 1] |= TONEW_MASK;
        } else {
          TypingWord[VSI] |= TONEW_MASK;
          TypingWord[VSI + 1] |= TONEW_MASK;
        }
      } else if ((CHR(VSI) == KEY_U && CHR(VSI + 1) == KEY_A) ||
                 (CHR(VSI) == KEY_U && CHR(VSI + 1) == KEY_I) ||
                 (CHR(VSI) == KEY_U && CHR(VSI + 1) == KEY_U) ||
                 (CHR(VSI) == KEY_O && CHR(VSI + 1) == KEY_I)) {
        TypingWord[VSI] |= TONEW_MASK;
      } else if ((CHR(VSI) == KEY_I && CHR(VSI + 1) == KEY_O) ||
                 (CHR(VSI) == KEY_O && CHR(VSI + 1) == KEY_A)) {
        TypingWord[VSI + 1] |= TONEW_MASK;
      } else {
        // don't do anything
        tempDisableKey = true;
        isChanged = false;
        hCode = vDoNothing;
      }

      for (ii = VSI; ii < _index; ii++) {
        hData[_index - 1 - ii] = GET(TypingWord[ii]);
      }
    }

    return;
  }

  hCode = vWillProcess;
  hBPC = 0;

  for (ii = _index - 1; ii >= 0; ii--) {
    if (ii < VSI)
      break;
    hBPC++;
    switch (CHR(ii)) {
    case KEY_A:
    case KEY_U:
    case KEY_O:
      if (TypingWord[ii] & TONEW_MASK) {
        // restore and disable temporary
        if (TypingWord[ii] & STANDALONE_MASK) {
          hCode = vWillProcess;
          if (CHR(ii) == KEY_U) {
            TypingWord[ii] =
                KEY_W | ((TypingWord[ii] & CAPS_MASK) ? CAPS_MASK : 0);
          } else if (CHR(ii) == KEY_O) {
            hCode = vRestore;
            TypingWord[ii] =
                KEY_O | ((TypingWord[ii] & CAPS_MASK) ? CAPS_MASK : 0);
            isRestoredW = true;
          }
          hData[_index - 1 - ii] = TypingWord[ii];
        } else {
          hCode = vRestore;
          TypingWord[ii] &= ~TONEW_MASK;
          hData[_index - 1 - ii] = TypingWord[ii];
          isRestoredW = true;
          //_index++;
        }

        tempDisableKey = true;
      } else {
        TypingWord[ii] |= TONEW_MASK;
        TypingWord[ii] &= ~TONE_MASK;
        hData[_index - 1 - ii] = GET(TypingWord[ii]);
      }
      break;

    default:
      hData[_index - 1 - ii] = GET(TypingWord[ii]);
      break;
    }
  }
  hNCC = hBPC;

  if (isRestoredW) {
    //_index = 0;
  }
}

void reverseLastStandaloneChar(const Uint32 &keyCode, const bool &isCaps) {
  hCode = vWillProcess;
  hBPC = 0;
  hNCC = 1;
  hExt = 4;
  TypingWord[_index - 1] =
      (keyCode | TONEW_MASK | STANDALONE_MASK | (isCaps ? CAPS_MASK : 0));
  hData[0] = GET(TypingWord[_index - 1]);
}

void checkForStandaloneChar(const Uint16 &data, const bool &isCaps,
                            const Uint32 &keyWillReverse) {
  if (CHR(_index - 1) == keyWillReverse &&
      TypingWord[_index - 1] & TONEW_MASK) {
    hCode = vWillProcess;
    hBPC = 1;
    hNCC = 1;
    TypingWord[_index - 1] = data | (isCaps ? CAPS_MASK : 0);
    hData[0] = GET(TypingWord[_index - 1]);
    return;
  }

  // check standalone w -> ư

  if (_index > 0 && CHR(_index - 1) == KEY_U && keyWillReverse == KEY_O) {
    insertKey(keyWillReverse, isCaps);
    reverseLastStandaloneChar(keyWillReverse, isCaps);
    return;
  }

  if (_index == 0) { // zero char
    insertKey(data, isCaps, false);
    reverseLastStandaloneChar(keyWillReverse, isCaps);
    return;
  } else if (_index == 1) { // 1 char
    for (i = 0; i < standaloneWbad.size(); i++) {
      if (CHR(0) == standaloneWbad[i]) {
        insertKey(data, isCaps);
        return;
      }
    }
    insertKey(data, isCaps, false);
    reverseLastStandaloneChar(keyWillReverse, isCaps);
    return;
  } else if (_index == 2) {
    for (i = 0; i < doubleWAllowed.size(); i++) {
      if (CHR(0) == doubleWAllowed[i][0] && CHR(1) == doubleWAllowed[i][1]) {
        insertKey(data, isCaps, false);
        reverseLastStandaloneChar(keyWillReverse, isCaps);
        return;
      }
    }
    insertKey(data, isCaps);
    return;
  }

  insertKey(data, isCaps);
}

void upperCaseFirstCharacter() {
  if (!(TypingWord[0] & CAPS_MASK)) {
    hCode = vWillProcess;
    hBPC = 0;
    hNCC = 1;
    TypingWord[0] |= CAPS_MASK;
    hData[0] = GET(TypingWord[0]);
    upperCaseStatus = 0;
    if (vUseMacro)
      hMacroKey[0] |= CAPS_MASK;
  }
}

void handleMainKey(const Uint16 &data, const bool &isCaps) {
  // if is Z key, remove mark
  if (IS_KEY_Z(data)) {
    removeMark();
    if (!isChanged) {
      insertKey(data, isCaps);
    }
    return;
  }

  if (data == KEY_LEFT_BRACKET) { // standalone key [
    checkForStandaloneChar(data, isCaps, KEY_O);
    return;
  }

  if (data == KEY_RIGHT_BRACKET) { // standalone key }
    checkForStandaloneChar(data, isCaps, KEY_U);
    return;
  }

  // if is D key
  if (IS_KEY_D(data)) {
    isCorect = false;
    isChanged = false;
    k = _index;
    for (i = 0; i < consonantD.size(); i++) {
      if (_index < consonantD[i].size())
        continue;
      isCorect = true;
      checkCorrectVowel(consonantD, i, k, data);

      // allow d after consonant
      if (!isCorect && _index - 2 >= 0 && CHR(_index - 1) == KEY_D &&
          IS_CONSONANT(CHR(_index - 2))) {
        isCorect = true;
      }
      if (isCorect) {
        isChanged = true;
        insertD(data, isCaps);
        break;
      }
    }

    if (!isChanged) {
      insertKey(data, isCaps);
    }
    return;
  }

  // if is mark key
  if (IS_MARK_KEY(data)) {
    for (i = 0; i < vowelForMark.size(); i++) {
      vector<vector<Uint16>> &charset = vowelForMark[i];
      isCorect = false;
      isChanged = false;
      k = _index;
      for (l = 0; l < charset.size(); l++) {
        if (_index < charset[l].size())
          continue;
        isCorect = true;
        checkCorrectVowel(charset, l, k, data);

        if (isCorect) {
          isChanged = true;
          if (IS_KEY_S(data))
            insertMark(MARK1_MASK);
          else if (IS_KEY_F(data))
            insertMark(MARK2_MASK);
          else if (IS_KEY_R(data))
            insertMark(MARK3_MASK);
          else if (IS_KEY_X(data))
            insertMark(MARK4_MASK);
          else if (IS_KEY_J(data))
            insertMark(MARK5_MASK);
          break;
        }
      }

      if (isCorect) {
        break;
      }
    }

    if (!isChanged) {
      insertKey(data, isCaps);
    }

    return;
  }

  // check Vowel
  if (vInputType == vVNI) {
    for (i = _index - 1; i >= 0; i--) {
      if (CHR(i) == KEY_O || CHR(i) == KEY_A || CHR(i) == KEY_E) {
        VEI = i;
        break;
      }
    }
  }

  keyForAEO = ((vInputType != vVNI)
                   ? data
                   : ((data == KEY_7 || data == KEY_8
                           ? KEY_W
                           : (data == KEY_6 ? TypingWord[VEI] : data))));
  vector<vector<Uint16>> &charset = vowel[keyForAEO];
  isCorect = false;
  isChanged = false;
  k = _index;
  for (i = 0; i < charset.size(); i++) {
    if (_index < charset[i].size())
      continue;
    isCorect = true;
    checkCorrectVowel(charset, i, k, data);

    if (isCorect) {
      isChanged = true;
      if (IS_KEY_DOUBLE(data)) {
        insertAOE(keyForAEO, isCaps);
      } else if (IS_KEY_W(data)) {
        if (vInputType == vVNI) {
          for (j = _index - 1; j >= 0; j--) {
            if (CHR(j) == KEY_O || CHR(j) == KEY_U || CHR(j) == KEY_A ||
                CHR(j) == KEY_E) {
              VEI = j;
              break;
            }
          }
          if ((data == KEY_7 && CHR(VEI) == KEY_A &&
               (VEI - 1 >= 0 ? CHR(VEI - 1) != KEY_U : true)) ||
              (data == KEY_8 && (CHR(VEI) == KEY_O || CHR(VEI) == KEY_U)))
            break;
        }
        insertW(keyForAEO, isCaps);
      }
      break;
    }
  }

  if (!isChanged) {
    if (data == KEY_W && vInputType != vSimpleTelex1) {
      checkForStandaloneChar(data, isCaps, KEY_U);
    } else {
      insertKey(data, isCaps);
    }
  }
}

void handleQuickTelex(const Uint16 &data, const bool &isCaps) {
  hCode = vWillProcess;
  hBPC = 1;
  hNCC = 2;
  hData[1] = quickTelex[data][0] | (isCaps ? CAPS_MASK : 0);
  hData[0] = quickTelex[data][1] | (isCaps ? CAPS_MASK : 0);
  insertKey(quickTelex[data][1], isCaps, false);
}

bool checkRestoreIfWrongSpelling(const int &handleCode) {
  for (ii = 0; ii < _index; ii++) {
    if (!IS_CONSONANT(CHR(ii)) &&
        (TypingWord[ii] & MARK_MASK || TypingWord[ii] & TONE_MASK ||
         TypingWord[ii] & TONEW_MASK)) {

      hCode = handleCode;
      hBPC = _index;
      hNCC = stateIndex;
      for (i = 0; i < stateIndex; i++) {
        TypingWord[i] = KeyStates[i];
        hData[stateIndex - 1 - i] = TypingWord[i];
      }
      _index = stateIndex;
      return true;
    }
  }
  return false;
}

void vTempOffSpellChecking() {
  if (useSpellCheckingBefore) {
    vCheckSpelling = vCheckSpelling ? 0 : 1;
  }
}

void vSetCheckSpelling() { useSpellCheckingBefore = vCheckSpelling; }

void vTempOffEngine(const bool &off) { willTempOffEngine = off; }

bool checkQuickConsonant() {
  if (_index <= 1)
    return false;
  l = 0;
  if (_index > 0) {
    if (vQuickStartConsonant &&
        quickStartConsonant.find(CHR(0)) != quickStartConsonant.end()) {
      hCode = vRestore;
      hBPC = _index;
      hNCC = _index + 1;
      if (_index < MAX_BUFF - 1)
        _index++;
      // right shift
      for (i = _index - 1; i >= 2; i--) {
        TypingWord[i] = TypingWord[i - 1];
      }
      TypingWord[1] =
          quickStartConsonant[CHR(0)][1] |
          ((TypingWord[0] & CAPS_MASK) && (TypingWord[2] & CAPS_MASK)
               ? CAPS_MASK
               : 0);
      TypingWord[0] = quickStartConsonant[CHR(0)][0] |
                      (TypingWord[0] & CAPS_MASK ? CAPS_MASK : 0);
      l = 1;
      ;
    }
    if (vQuickEndConsonant &&
        (_index - 2 >= 0 && !IS_CONSONANT(CHR(_index - 2))) &&
        quickEndConsonant.find(CHR(_index - 1)) != quickEndConsonant.end()) {
      hCode = vRestore;
      if (l == 1) {
        hNCC++;
      } else {
        hBPC = 1;
        hNCC = 2;
      }
      if (_index < MAX_BUFF - 1)
        _index++;
      TypingWord[_index - 1] =
          quickEndConsonant[CHR(_index - 2)][1] |
          (TypingWord[_index - 2] & CAPS_MASK ? CAPS_MASK : 0);
      TypingWord[_index - 2] =
          quickEndConsonant[CHR(_index - 2)][0] |
          (TypingWord[_index - 2] & CAPS_MASK ? CAPS_MASK : 0);

      l = 1;
    }
    if (l == 1) {
      hasHandleQuickConsonant = true;
      for (i = _index - 1; i >= 0; i--) {
        hData[_index - 1 - i] = GET(TypingWord[i]);
      }
      return true;
    }
  }
  return false;
}
/*==========================================================================================================*/

void vEnglishMode(const vKeyEventState &state, const Uint16 &data,
                  const bool &isCaps, const bool &otherControlKey) {
  hCode = vDoNothing;
  if (state == vKeyEventState::MouseDown || (otherControlKey && !isCaps)) {
    hMacroKey.clear();
    willTempOffEngine = false;
  } else if (data == KEY_SPACE) {
    if (!hasHandledMacro && findMacro(hMacroKey, hMacroData)) {
      hCode = vReplaceMaro;
      hBPC = (Byte)hMacroKey.size();
    }
    hMacroKey.clear();
    willTempOffEngine = false;
  } else if (data == KEY_DELETE) {
    if (hMacroKey.size() > 0) {
      hMacroKey.pop_back();
    } else {
      willTempOffEngine = false;
    }
  } else {
    if (isWordBreak(vKeyEvent::Keyboard, state, data) &&
        std::find(charKeyCode.begin(), charKeyCode.end(), data) ==
            charKeyCode.end()) {
      hMacroKey.clear();
      willTempOffEngine = false;
    } else {
      if (!willTempOffEngine)
        hMacroKey.push_back(data | (isCaps ? CAPS_MASK : 0));
    }
  }
}

void vKeyHandleEvent(const vKeyEvent &event, const vKeyEventState &state,
                     const Uint16 &data, const Uint8 &capsStatus,
                     const bool &otherControlKey) {
  isCaps = (capsStatus == 1 || // shift
             capsStatus == 2);  // caps lock
  if ((IS_NUMBER_KEY(data) && capsStatus == 1) || otherControlKey ||
      isWordBreak(event, state, data) || (_index == 0 && IS_NUMBER_KEY(data))) {
    hCode = vDoNothing;
    hBPC = 0;
    hNCC = 0;
    hExt = 1; // word break

    // check macro feature
    if (vUseMacro && isMacroBreakCode(data) && !hasHandledMacro &&
        findMacro(hMacroKey, hMacroData)) {
      hCode = vReplaceMaro;
      hBPC = (Byte)hMacroKey.size();
      hasHandledMacro = true;
    } else if ((vQuickStartConsonant || vQuickEndConsonant) &&
               !tempDisableKey && isMacroBreakCode(data)) {
      checkQuickConsonant();
    } else if (vRestoreIfWrongSpelling &&
               isWordBreak(
                   event, state,
                   data)) { // restore key if wrong spelling with break-key
      if (!tempDisableKey && vCheckSpelling) {
        checkSpelling(true); // force check spelling
      }
      if (tempDisableKey &&
          !checkRestoreIfWrongSpelling(vRestoreAndStartNewSession)) {
        hCode = vDoNothing;
      }
    }

    isCharKeyCode =
        state == KeyDown && std::find(charKeyCode.begin(), charKeyCode.end(),
                                      data) != charKeyCode.end();
    if (!isCharKeyCode) { // clear all line cache
      specialChar.clear();
      typingStates.clear();
    } else { // check and save current word
      if (spaceCount > 0) {
        saveWord(KEY_SPACE, spaceCount);
        spaceCount = 0;
      } else {
        saveWord();
      }
      specialChar.push_back(data | (isCaps ? CAPS_MASK : 0));
      hExt = 3; // normal word
    }

    if (hCode == vDoNothing) {
      startNewSession();
      vCheckSpelling = useSpellCheckingBefore;
      willTempOffEngine = false;
    } else if (hCode == vReplaceMaro || hasHandleQuickConsonant) {
      _index = 0;
    }

    // insert key for macro function
    if (vUseMacro) {
      if (isCharKeyCode) {
        hMacroKey.push_back(data | (isCaps ? CAPS_MASK : 0));
      } else {
        hMacroKey.clear();
      }
    }

    if (vUpperCaseFirstChar) {
      if (data == KEY_DOT)
        upperCaseStatus = 1;
      else if (data == KEY_ENTER || data == KEY_RETURN)
        upperCaseStatus = 2;
      else
        upperCaseStatus = 0;
    }
  } else if (data == KEY_SPACE) {
    if (!tempDisableKey && vCheckSpelling) {
      checkSpelling(true); // force check spelling
    }
    if (vUseMacro && !hasHandledMacro &&
        findMacro(hMacroKey, hMacroData)) { // macro
      hCode = vReplaceMaro;
      hBPC = (Byte)hMacroKey.size();
      spaceCount++;
      hasHandledMacro = true;
    } else if ((vQuickStartConsonant || vQuickEndConsonant) &&
               !tempDisableKey && checkQuickConsonant()) {
      spaceCount++;
    } else if (vRestoreIfWrongSpelling && tempDisableKey &&
               !hasHandledMacro) { // restore key if wrong spelling
      if (!checkRestoreIfWrongSpelling(vRestore)) {
        hCode = vDoNothing;
      }
      spaceCount++;
    } else { // do nothing with SPACE KEY
      hCode = vDoNothing;
      spaceCount++;
    }
    if (vUseMacro) {
      hMacroKey.clear();
    }
    if (vUpperCaseFirstChar && upperCaseStatus == 1) {
      upperCaseStatus = 2;
    }
    // save word
    if (spaceCount == 1) {
      if (specialChar.size() > 0) {
        saveSpecialChar();
      } else {
        saveWord();
      }
    }
    vCheckSpelling = useSpellCheckingBefore;
    willTempOffEngine = false;
  } else if (data == KEY_DELETE) {
    hCode = vDoNothing;
    hExt = 2; // delete
    if (specialChar.size() > 0) {
      specialChar.pop_back();
      if (specialChar.size() == 0) {
        restoreLastTypingState();
      }
    } else if (spaceCount > 0) { // previous char is space
      spaceCount--;
      if (spaceCount == 0) { // restore word
        restoreLastTypingState();
      }
    } else {
      if (stateIndex > 0) {
        stateIndex--;
      }
      if (_index > 0) {
        _index--;
        if (longWordHelper.size() > 0) {
          // right shift
          for (i = MAX_BUFF - 1; i > 0; i--) {
            TypingWord[i] = TypingWord[i - 1];
          }
          TypingWord[0] = longWordHelper.back();
          longWordHelper.pop_back();
          _index++;
        }
        if (vCheckSpelling)
          checkSpelling();
      }
      if (vUseMacro && hMacroKey.size() > 0) {
        hMacroKey.pop_back();
      }

      hBPC = 0;
      hNCC = 0;
      hExt = 2; // delete key
      if (_index == 0) {
        startNewSession();
        specialChar.clear();
        restoreLastTypingState();
      } else { // August 23rd continue check grammar
        checkGrammar(1);
      }
    }
  } else { // START AND CHECK KEY
    if (willTempOffEngine) {
      hCode = vDoNothing;
      hExt = 3;
      return;
    }
    if (spaceCount > 0) {
      hBPC = 0;
      hNCC = 0;
      hExt = 0;
      startNewSession();
      // continute save space
      saveWord(KEY_SPACE, spaceCount);
      spaceCount = 0;
    } else if (specialChar.size() > 0) {
      saveSpecialChar();
    }

    insertState(data, isCaps); // save state

    if (!IS_SPECIALKEY(data) || tempDisableKey) { // do nothing
      if (vQuickTelex && IS_QUICK_TELEX_KEY(data)) {
        handleQuickTelex(data, isCaps);
        return;
      } else {
        hCode = vDoNothing;
        hBPC = 0;
        hNCC = 0;
        hExt = 3; // normal key
        insertKey(data, isCaps);
      }
    } else { // check and update key
      // restore state
      hCode = vDoNothing;
      hExt = 3; // normal key
      handleMainKey(data, isCaps);
    }

    if (!vFreeMark && !IS_KEY_D(data)) {
      if (hCode == vDoNothing) {
        checkGrammar(-1);
      } else {
        checkGrammar(0);
      }
    }

    if (hCode == vRestore) {
      insertKey(data, isCaps);
      stateIndex--;
    }

    // insert or replace key for macro feature
    if (vUseMacro) {
      if (hCode == vDoNothing) {
        hMacroKey.push_back(data | (isCaps ? CAPS_MASK : 0));
      } else if (hCode == vWillProcess || hCode == vRestore) {
        for (i = 0; i < hBPC; i++) {
          if (hMacroKey.size() > 0) {
            hMacroKey.pop_back();
          }
        }
        for (i = _index - hBPC; i < hNCC + (_index - hBPC); i++) {
          hMacroKey.push_back(TypingWord[i]);
        }
      }
    }

    if (vUpperCaseFirstChar) {
      if (_index == 1 && upperCaseStatus == 2) {
        upperCaseFirstCharacter();
      }
      upperCaseStatus = 0;
    }

    // case [ ]
    if (IS_BRACKET_KEY(data) &&
        ((IS_BRACKET_KEY((Uint16)hData[0])) || vInputType == vSimpleTelex1 ||
         vInputType == vSimpleTelex2)) {
      if (_index - (hCode == vWillProcess ? hBPC : 0) > 0) {
        _index--;
        saveWord();
      }
      _index = 0;
      tempDisableKey = false;
      stateIndex = 0;
      hExt = 3;
      specialChar.push_back(data | (isCaps ? CAPS_MASK : 0));
    }
  }

  // Debug
  // cout<<"index "<<(int)_index<< ", stateIndex "<<(int)_stateIndex<<", word
  // "<<_typingStates.size()<<", long word "<<_longWordHelper.size()<< endl;
  // cout<<"backspace "<<(int)hBPC<<endl;
  // cout<<"new char "<<(int)hNCC<<endl<<endl;
}
