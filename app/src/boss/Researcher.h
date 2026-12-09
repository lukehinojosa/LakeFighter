#pragma once

class TransectBoss;
enum class HandState;

// The researcher's face, picked from what the hands are up to
enum class ResearcherFace
{
    Smile,
    Focused, // Lining up a smack or grab
    Delighted, // The player is in the sample bag
    Ouch, // A hand or Ruggles was just hit, or a hand is dazed
    Dizzy // Beaten
};

// How the researcher standing behind the beach should look this frame
struct ResearcherPose
{
    float x = 0.0f; // World x of his middle
    float distance = 0.0f; // 1 far out on the lake, 0 at the shore
    float lean = 0.0f; // -1 to 1, toward the hand that is busy
    float look = 0.0f; // -1 to 1, toward the player, or toward Ruggles
    bool watchingRuggles = false; // Turns his head further, to follow the dog across
    bool facingAway = false; // Wading off after he is beaten
    bool snorkelling = false; // At the party: mask and snorkel on, and no lake around his waist
    bool leftArmResting = false; // Hanging in the water at his side
    bool rightArmResting = false;
    ResearcherFace face = ResearcherFace::Smile;
};

// Ruggles has the hand's place while he rushes across, digs, and runs off
bool isRugglesState(HandState state);

ResearcherPose researcherPoseFor(const TransectBoss& boss);
