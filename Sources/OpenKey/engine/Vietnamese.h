//
//  Vietnamese.h
//  OpenKey
//
//  Created by Tuyen on 1/19/19.
//  Copyright © 2019 Tuyen Mai. All rights reserved.
//

#ifndef Vietnamese_h
#define Vietnamese_h
#include "DataType.h"
#include <map>
#include <vector>

using namespace std;

extern Uint16 douKey[2][2];

extern map<Uint16, vector<vector<Uint16>>> vowel;
extern map<Uint16, vector<vector<Uint32>>> vowelCombine;
extern map<Uint16, vector<vector<Uint16>>> vowelForMark;
extern vector<vector<Uint16>> consonantD;
extern vector<vector<Uint16>> consonantTable;
extern vector<vector<Uint16>> endConsonantTable;
extern vector<Uint16> standaloneWbad;
extern vector<vector<Uint16>> doubleWAllowed;

extern map<Uint32, vector<Uint16>> codeTable[];
extern Uint16 unicodeCompoundMark[];

extern map<Uint32, vector<Uint16>> quickTelex;
extern map<Uint16, vector<Uint16>> quickStartConsonant;
extern map<Uint16, vector<Uint16>> quickEndConsonant;
extern map<Uint32, Uint32> characterMap;

extern Uint16 keyCodeToCharacter(const Uint32 &keyCode);
#endif /* Vietnamese_h */
