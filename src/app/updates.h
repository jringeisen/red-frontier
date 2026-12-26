// New versions of the game. Only the Mac app for players can replace itself; every other build has none of this.
#pragma once
#include <memory>

namespace rf {
class Updates {
public:
    virtual ~Updates() = default;
    virtual void check() = 0;                 // because the player asked
    virtual bool automatic() const = 0;       // looks by itself about once a day; off until the player agrees
    virtual void setAutomatic(bool on) = 0;
    virtual void atMenu(bool yes) = 0;        // every frame. A new version is only announced at the main menu
};
std::unique_ptr<Updates> makeUpdates();       // null: this copy cannot update itself
} // namespace rf
