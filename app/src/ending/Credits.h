#pragma once

#include <string>
#include <vector>

struct CreditLine
{
    std::string text; // Empty for a gap
    bool heading = false;
};

// Reads the credits, with gaps between sections. Returns what went wrong, or nothing.
std::string loadCredits(const std::string& path, std::vector<CreditLine>& out);
