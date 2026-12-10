#ifndef FINDING_H
#define FINDING_H

#include <string>

using namespace std;

struct Finding {
  string category;
  string title;
  string evidence;
  string method = "Пассивный";
};

#endif
