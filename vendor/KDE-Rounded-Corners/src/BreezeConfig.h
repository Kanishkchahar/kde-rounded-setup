#pragma once

class KConfig;

namespace ShapeCorners
{
// Returns whether the decoration settings changed and need a reload.
bool updateBreezeConfig(KConfig &config, bool suppress);
}
