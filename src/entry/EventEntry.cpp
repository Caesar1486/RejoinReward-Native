#include "entry/EventEntry.h"

#include "ll/api/event/player/PlayerDisconnectEvent.h"
#include "ll/api/event/player/PlayerJoinEvent.h"
#include "mc/world/actor/player/Player.h"

namespace rejoin::entry {

bool EventEntry::subscribe() {
    if (mJoinListener) return true; // 幂等

    mJoinListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::PlayerJoinEvent>(
        [this](ll::event::PlayerJoinEvent& event) noexcept {
            auto& player = event.self();
            if (player.isSimulatedPlayer()) return;
            mService.onJoin(player.getXuid(), player.getRealName(), true, &player);
        }
    );
    if (!mJoinListener) {
        mLog.error("PlayerJoinEvent 订阅失败");
        return false;
    }

    mLeaveListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::PlayerDisconnectEvent>(
        [this](ll::event::PlayerDisconnectEvent& event) noexcept { mService.onLeave(event.self().getXuid()); }
    );
    if (!mLeaveListener) mLog.warn("PlayerDisconnectEvent 订阅失败：离开时间只能在下次登录时回填");

    mLog.info("进服/离服事件已订阅");
    return true;
}

void EventEntry::unsubscribe() {
    auto& bus = ll::event::EventBus::getInstance();
    if (mJoinListener) {
        (void)bus.removeListener(mJoinListener);
        mJoinListener.reset();
    }
    if (mLeaveListener) {
        (void)bus.removeListener(mLeaveListener);
        mLeaveListener.reset();
    }
}

} // namespace rejoin::entry
