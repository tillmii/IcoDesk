/*
  RandomUtils.cpp - A few utility functions to do different things.
  Created by Till Michels, February 24, 2023.
*/

#include "Arduino.h"
#include "RandomUtils.h"

#include <cstring>

unsigned int RandomUtils::convertHexStringTo16BitColor(const char *hexStr)
{
  long color = strtoul(hexStr + 1, 0, 16);
  return (((color & 0xf80000) >> 8) | ((color & 0xfc00) >> 5) | ((color & 0xf8) >> 3));
}

char* RandomUtils::concat(const char* str1, const char* str2) {
    size_t len1 = strlen(str1);
    size_t len2 = strlen(str2);
    char* result = new char[len1 + len2 + 1]; // +1 für den Nullterminator
    
    strcpy(result, str1); // Kopiere den Inhalt von str1 in das Ergebnis
    strcat(result, str2); // Hänge den Inhalt von str2 an das Ergebnis an
    
    return result;
}