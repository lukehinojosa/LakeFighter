#include <doctest/doctest.h>

#include "settings/PlayerSettings.h"

TEST_CASE("Player settings read back what was saved, and bad lines change nothing")
{
    PlayerSettings settings;
    settings.master = 7;
    settings.music = 0;
    settings.effects = 4;
    PlayerSettings copy = PlayerSettings::fromText(settings.toText());
    CHECK(copy.master == 7);
    CHECK(copy.music == 0);
    CHECK(copy.effects == 4);
    CHECK(copy.musicLevel() == doctest::Approx(0.0f));
    CHECK(copy.masterLevel() == doctest::Approx(0.7f));

    PlayerSettings odd = PlayerSettings::fromText("master = 99\nmusic=abc\n  effects =3  \nnonsense\nvolume = 2\n");
    CHECK(odd.master == PlayerSettings::MAX_VOLUME);
    CHECK(odd.music == PlayerSettings::MAX_VOLUME);
    CHECK(odd.effects == 3);

    PlayerSettings empty = PlayerSettings::fromText("");
    CHECK(empty.master == PlayerSettings::MAX_VOLUME);
}
