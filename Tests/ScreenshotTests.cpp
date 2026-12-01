#include <catch2/catch_test_macros.hpp>

#include <editor/editor.h>

namespace
{
    struct ScreenshotFixture
    {
        ScreenshotFixture()    { folder.createDirectory(); }
        ~ScreenshotFixture()   { folder.deleteRecursively(); }

        juce::ScopedJuceInitialiser_GUI juceInitialiser;
        juce::File folder { juce::File::createTempFile ("screenshots") };
    };

    // Blue, with its last pixel red
    juce::Image bluePicture()
    {
        juce::Image picture (juce::Image::RGB, 880, 624, false);
        juce::Graphics (picture).fillAll (juce::Colours::blue);
        picture.setPixelAt (879, 623, juce::Colours::red);
        return picture;
    }
}

//==============================================================================
TEST_CASE_METHOD (ScreenshotFixture, "A screenshot is saved as a PNG of the same size", "[screenshot][ui]")
{
    const auto file = folder.getChildFile ("Acme.png");

    REQUIRE (Screenshot::writePng (bluePicture(), file).wasOk());

    const auto saved = juce::PNGImageFormat::loadFrom (file);
    CHECK (saved.getWidth() == 880);
    CHECK (saved.getHeight() == 624);
    CHECK (saved.getPixelAt (879, 623) == juce::Colours::red);

    // Nothing left beside it
    CHECK (folder.getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 1);
}

TEST_CASE_METHOD (ScreenshotFixture, "A screenshot that can't be taken or saved says so and leaves no file", "[screenshot][ui]")
{
    SECTION ("No picture")
    {
        const auto file = folder.getChildFile ("Acme.png");

        const auto result = Screenshot::writePng (juce::Image(), file);

        CHECK (result.getErrorMessage() == "The screenshot couldn't be taken.");
        CHECK_FALSE (file.exists());
    }

    SECTION ("Nowhere to write")
    {
        const auto file = folder.getChildFile ("missing").getChildFile ("Acme.png");
        const auto result = Screenshot::writePng (juce::Image (juce::Image::RGB, 4, 4, true), file);

        CHECK (result.getErrorMessage() == "The screenshot couldn't be saved to " + file.getFullPathName());
        CHECK_FALSE (file.exists());
    }
}

TEST_CASE_METHOD (ScreenshotFixture, "A screenshot is named after the plugin and the time, and never replaces another", "[screenshot]")
{
    const juce::Time time (2026, 0, 31, 14, 3, 22);

    const auto first = Screenshot::fileIn (folder, "Acme", time);
    CHECK (first == folder.getChildFile ("Acme 2026-01-31 14.03.22.png"));

    REQUIRE (first.create().wasOk());
    CHECK (Screenshot::fileIn (folder, "Acme", time) == folder.getChildFile ("Acme 2026-01-31 14.03.22(2).png"));

    // A name a file can't have
    CHECK (Screenshot::fileIn (folder, "Acme: One", time).getFileName() == "Acme One 2026-01-31 14.03.22.png");
}
