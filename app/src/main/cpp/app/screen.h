#pragma once

#include "core/input.h"

class Renderer;

enum class ScreenId { Hub, JellyJar, BlockStack, EchoRunner, OrbitHop, Snake, Emberdeep };

class Screen {
public:
    virtual ~Screen() = default;
    virtual void update(float dt) = 0;
    virtual void draw(Renderer& renderer) = 0;
    virtual void onKey(Key key, bool down) = 0;
    virtual void onSuspend() {}  // app moved to the background or lost focus
};
