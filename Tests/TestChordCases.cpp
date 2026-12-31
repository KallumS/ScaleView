/*
    The names every copy of the chord reader has to give: ScaleView Pro's own,
    over every set of notes with no key and a dozen voicings in each key. The
    file is ScaleView-for-Reaper's tests/chord_cases.tsv, byte for byte, which
    its suite reads too (its decision 0020). No JUCE, no host.
*/

#include "../Source/ScaleModel.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace scaleview;

namespace
{
// "C# Minor (Natural)": the root is up to the first space.
Key keyNamed (const std::string& name, bool& found)
{
    if (name == "-") { found = true; return buildKey (-1, -1); }

    const auto space = name.find (' ');
    const auto root = name.substr (0, space), scale = name.substr (space + 1);
    int rootIndex = -1, scaleIndex = -1;
    for (size_t i = 0; i < roots.size(); ++i)  if (root  == roots[i].name)  rootIndex  = static_cast<int> (i);
    for (size_t i = 0; i < scales.size(); ++i) if (scale == scales[i].name) scaleIndex = static_cast<int> (i);
    found = rootIndex >= 0 && scaleIndex >= 0;
    return buildKey (rootIndex, scaleIndex);
}
}

int main()
{
    std::ifstream file (SCALEVIEW_CHORD_CASES);
    int count = 0, wrong = 0;

    for (std::string line; std::getline (file, line);)
    {
        if (line.empty() || line[0] == '#') continue;

        std::istringstream fields (line);
        std::string keyName, noteList, name;
        std::getline (fields, keyName, '\t');
        std::getline (fields, noteList, '\t');
        std::getline (fields, name);

        std::vector<int> notes;
        std::istringstream list (noteList);
        for (int note; list >> note;) notes.push_back (note);

        bool found = false;
        const auto key = keyNamed (keyName, found);
        const std::string got = found ? chordName (notes, key) : "an unknown key";
        ++count;
        if (got != name && ++wrong <= 10)
            std::printf ("FAIL: %s, %s: wanted %s, got %s\n",
                         keyName.c_str(), noteList.c_str(), name.c_str(), got.c_str());
    }

    if (count < 5000) { std::printf ("FAIL: only %d cases were read\n", count); return 1; }
    if (wrong > 0) { std::printf ("%d of %d cases differ from ScaleView Pro\n", wrong, count); return 1; }
    std::printf ("%d cases read as ScaleView Pro reads them\nPASS\n", count);
    return 0;
}
