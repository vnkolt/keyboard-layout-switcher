#ifndef INPUT_SOURCE_H
#define INPUT_SOURCE_H

#include <string>

struct InputSource
{
    int index;             // position in the desktop's layout list
    std::string id;        // e.g. "ru+ruchey_ru"
    std::string name;      // e.g. "Russian (engineering, RU)"
    std::string shortName; // e.g. "ru"
    bool active;
};

#endif
