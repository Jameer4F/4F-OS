#pragma once
#include <Arduino.h>
#include <TFT_eSPI.h>
namespace Utilities { void begin(); void draw(TFT_eSPI&); void tick(); void move(int); void select(); void back(); bool isOpen(); }
