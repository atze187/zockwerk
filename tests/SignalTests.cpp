// SPDX-License-Identifier: AGPL-3.0-or-later
#include <catch2/catch_test_macros.hpp>
#include <zockwerk/SignalWriter.h>

#include <thread>

using namespace zockwerk;

static const std::vector<SignalInfo> infos {
    { "x", SignalKind::Continuous, 0, 10 }, { "hit", SignalKind::Event, 0, 1 }, { "on", SignalKind::State, 0, 1 }
};

TEST_CASE("Werte kommen vor den Ereignissen desselben Schritts an")
{
    SignalQueue q;
    SignalWriter w(infos);
    w.emit(1, 0.5f);
    w.set(0, 3.0f);
    w.commit(100, q);
    REQUIRE(q.peek()->signal == 0);
    q.pop();
    REQUIRE(q.peek()->signal == 1);
    REQUIRE(q.peek()->timeNs == 100);
    q.pop();
    REQUIRE(q.peek() == nullptr);
}

TEST_CASE("Nur Aenderungen werden gesendet, Werte bleiben in ihren Grenzen")
{
    SignalQueue q;
    SignalWriter w(infos);
    w.set(0, 99.0f);
    w.commit(0, q);
    REQUIRE(q.peek()->value == 10.0f);
    q.pop();
    w.set(0, 10.0f);
    w.commit(1, q);
    REQUIRE(q.peek() == nullptr);
}

TEST_CASE("Volle Warteschlange: Werte werden nachgeholt, Ereignisse gezaehlt")
{
    SignalQueue q;
    while (q.push({ 0, 0, 0 })) {}
    SignalWriter w(infos);
    w.set(0, 5.0f);
    w.emit(1);
    w.commit(1, q);
    REQUIRE(w.droppedEvents() == 1);
    while (q.peek() != nullptr) q.pop();
    w.commit(2, q);
    REQUIRE(q.peek() != nullptr);
    REQUIRE(q.peek()->value == 5.0f);
}

TEST_CASE("Warteschlange verliert zwischen zwei Threads nichts")
{
    constexpr int total = 200000;
    SpscQueue<int, 256> q;
    std::thread producer([&] {
        for (int i = 0; i < total; ++i)
            while (! q.push(i)) std::this_thread::yield();
    });
    bool ordered = true;
    for (int expected = 0; expected < total;)
    {
        if (const auto* v = q.peek()) { ordered = ordered && *v == expected; q.pop(); ++expected; }
        else std::this_thread::yield();
    }
    producer.join();
    REQUIRE(ordered);
}
