#include "InputTypes.h"

const char* buttonLabel(Button button)
{
    switch (button)
    {
    case Button::LS:
        return "LS";
    case Button::MS:
        return "MS";
    case Button::HS:
        return "HS";
    case Button::LF:
        return "LF";
    case Button::MF:
        return "MF";
    case Button::HF:
        return "HF";
    case Button::Throw:
        return "Throw";
    case Button::Start:
        return "Start";
    default:
        return "?";
    }
}
