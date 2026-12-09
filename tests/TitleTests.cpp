#include <doctest/doctest.h>

#include "ui/PixelCanvas.h"
#include "ui/TitleIntro.h"

TEST_CASE("The title logo opens big in the middle, settles at the top with the fanfare, then the menu card arrives")
{
    const float logoHeight = 64.0f;
    TitlePose open = TitleIntro::poseAt(1.0f, logoHeight);
    CHECK_FALSE(open.done);
    CHECK(open.logoScale >= TitleIntro::INTRO_SCALE);
    CHECK(open.logoCentreY == doctest::Approx(PixelCanvas::HEIGHT / 2.0f).epsilon(0.1));
    CHECK(open.cardOffset >= PixelCanvas::HEIGHT);

    TitlePose landed = TitleIntro::poseAt(TitleIntro::MOVE_END, logoHeight);
    CHECK(landed.logoScale == doctest::Approx(1.0f));
    CHECK(landed.logoCentreY == doctest::Approx(TitleIntro::LOGO_TOP + logoHeight / 2.0f));

    TitlePose rest = TitleIntro::poseAt(TitleIntro::END, logoHeight);
    CHECK(rest.done);
    CHECK(rest.cardOffset == 0.0f);
    CHECK(rest.hintAlpha == 1.0f);
    CHECK(rest.logoScale == 1.0f);

    for (float t = 0.0f; t < TitleIntro::END; t += 0.05f)
    {
        TitlePose pose = TitleIntro::poseAt(t, logoHeight);
        CHECK(pose.logoCentreY - logoHeight * pose.logoScale / 2.0f > -1.0f); // Never pushed off the top
    }
}
