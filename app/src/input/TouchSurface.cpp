#include "TouchSurface.h"

#include <algorithm>

#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#include <raylib.h>
#endif

namespace
{
    std::vector<TouchPoint> sTouches;

#ifdef __EMSCRIPTEN__
    EM_BOOL onTouch(int eventType, const EmscriptenTouchEvent* pEvent, void*)
    {
        double cssWidth = 0.0;
        double cssHeight = 0.0;
        emscripten_get_element_css_size("#canvas", &cssWidth, &cssHeight);
        float scaleX = cssWidth > 0.0 ? (float)GetScreenWidth() / (float)cssWidth : 1.0f;
        float scaleY = cssHeight > 0.0 ? (float)GetScreenHeight() / (float)cssHeight : 1.0f;
        for (int index = 0; index < pEvent->numTouches; ++index)
        {
            const EmscriptenTouchPoint& point = pEvent->touches[index];
            if (!point.isChanged)
            {
                continue;
            }
            auto known = std::find_if(sTouches.begin(), sTouches.end(), [&](const TouchPoint& touch) { return touch.id == point.identifier; });
            if (eventType == EMSCRIPTEN_EVENT_TOUCHEND || eventType == EMSCRIPTEN_EVENT_TOUCHCANCEL)
            {
                if (known != sTouches.end())
                {
                    sTouches.erase(known);
                }
                continue;
            }
            TouchPoint touch{ point.identifier, (float)point.targetX * scaleX, (float)point.targetY * scaleY };
            if (known != sTouches.end())
            {
                *known = touch;
            }
            else
            {
                sTouches.push_back(touch);
            }
        }
        return EM_TRUE; // Stops the page scrolling, zooming or faking mouse clicks
    }
#endif
}

void installTouchSurface()
{
#ifdef __EMSCRIPTEN__
    // Clearing first takes raylib's handlers off, since registering only adds another
    emscripten_set_touchstart_callback("#canvas", nullptr, EM_TRUE, nullptr);
    emscripten_set_touchend_callback("#canvas", nullptr, EM_TRUE, nullptr);
    emscripten_set_touchmove_callback("#canvas", nullptr, EM_TRUE, nullptr);
    emscripten_set_touchcancel_callback("#canvas", nullptr, EM_TRUE, nullptr);
    emscripten_set_touchstart_callback("#canvas", nullptr, EM_TRUE, onTouch);
    emscripten_set_touchend_callback("#canvas", nullptr, EM_TRUE, onTouch);
    emscripten_set_touchmove_callback("#canvas", nullptr, EM_TRUE, onTouch);
    emscripten_set_touchcancel_callback("#canvas", nullptr, EM_TRUE, onTouch);
#endif
}

const std::vector<TouchPoint>& getTouchPoints()
{
    return sTouches;
}
