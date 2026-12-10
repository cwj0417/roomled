#pragma once

// 主机端 Arduino 兼容垫片：只提供主题代码需要的类型与宏
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifndef PROGMEM
#define PROGMEM
#endif

using std::abs;
using std::snprintf;
