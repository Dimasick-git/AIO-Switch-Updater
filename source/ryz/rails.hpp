/*
 * Ryazhenka Updater — who is on the rails of the console.
 * The system loses the Joy-Con there by itself. After a sleep it finds them again one by one, in up to 3.5 s; in the dock it does
 * not see them at all. Nobody has touched them, so they stay in the picture: until the system finds them, until one answers over
 * the air (then it was taken off) or until the time is up. Only what happens before the eyes is shown as a movement.
 * Copyright (c) 2026 Dimasick-git (RCU). GPL-3.0.
 */
#pragma once
#include <algorithm>
#include <array>

namespace rails {

/* seconds: lost this long after the news — the system did it; it is waited for this long; the second one comes this soon after the
 * first; out of the dock they come back this soon; no turns for this long — nobody was looking */
constexpr double kLose = 1.5, kFind = 6, kMate = 2.5, kHush = 1.5, kGap = 1;

/* what the system says: who is on a rail, how many left and right ones work over the air */
struct Seen { bool on[2] = { false, false }; int air[2] = { 0, 0 }; bool dock = false; };
enum class Step { Still, Slid, Undo };             ///< Slid — on or off just now; Undo — it did not slide off, that was the dock or the sleep

class Watch {
    struct Side { bool on = false, kept = false, wait = false; double lost = -1, off = -9; int air = 0; } m_[2];
    double m_last = -1, m_lose = 0, m_till = 0, m_hush = 0;
    bool m_dock = false;

public:
    bool On(int i) const { return m_[i].on; }
    bool Kept(int i) const { return m_[i].kept; }  ///< in the picture although the system does not see it now
    std::array<Step, 2> Turn(const Seen &s, double now, bool slept) {
        std::array<Step, 2> step{ Step::Still, Step::Still };
        const bool first = m_last < 0, gap = !first && (slept || now - m_last > kGap), turned = !first && s.dock != m_dock;
        m_last = now; m_dock = s.dock;
        if (gap || turned) {
            m_lose = now + kLose; m_till = now + kFind;
            if (turned && !s.dock) m_hush = now + kHush;
            for (int i = 0; i < 2; i++) {
                /* the loss is seen before the news of the sleep or of the dock */
                if ((slept || s.dock) && !m_[i].on && now - m_[i].off < 1) { m_[i].on = true; step[i] = Step::Undo; }
                m_[i].off = -9;
                m_[i].wait = m_[i].on;
            }
        }
        for (int i = 0; i < 2; i++) {
            Side &x = m_[i];
            const bool wait = x.wait && (s.dock || now < (x.lost < 0 ? m_lose : m_till));
            const bool quiet = first || gap || wait || now < m_hush;
            x.air = s.on[i] ? s.air[i] : std::min(x.air, s.air[i]);
            x.kept = false;
            if (s.on[i]) {
                if (x.on && x.lost >= 0) m_till = std::min(m_till, now + kMate);
            } else if (x.on && wait && s.air[i] <= x.air) {
                if (x.lost < 0) x.lost = now;
                x.kept = !s.dock;
                continue;
            }
            const bool late = x.lost >= 0;         /* the time is up and it is not there: taken off long ago */
            x.lost = -1;
            if (x.on == s.on[i]) continue;
            x.on = s.on[i];
            const bool show = !quiet && !late;
            if (show) step[i] = Step::Slid;
            if (!x.on) { x.off = show ? now : -9; x.wait = false; }
        }
        return step;
    }
};

}
