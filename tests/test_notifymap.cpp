// NotificationActionMap: bounded capacity, LRU eviction, one-shot take.
// Protects the macOS notification delegate; does not claim the real
// notification center ran the action (that's the native gate).

#include <QTest>

#include "../src/app/NotificationActionMap.h"

using namespace Lane;

class NotificationActionMapTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void takesTheRegisteredActionOnce()
    {
        NotificationActionMap map;
        bool ran = false;
        const QString key = map.add([&ran] { ran = true; });
        QVERIFY(!key.isEmpty());
        QVERIFY(map.take(key));
        QVERIFY(ran);
        // One-shot: a second take must not run it again.
        ran = false;
        QVERIFY(!map.take(key));
        QVERIFY(!ran);
    }

    void unknownKeysReturnFalse()
    {
        NotificationActionMap map;
        QVERIFY(!map.take(QStringLiteral("never-registered")));
        QVERIFY(!map.take({}));
    }

    void keysDoNotRepeatAcrossLaunches()
    {
        // Notification Center outlives the process: a repeated identifier
        // replaces the earlier toast and re-targets its button.
        NotificationActionMap before;
        NotificationActionMap after;
        QVERIFY(before.add([] {}) != after.add([] {}));
    }

    void capacityIsBounded()
    {
        NotificationActionMap map;
        QStringList keys;
        for (int i = 0; i < NotificationActionMap::kMaxEntries + 4; ++i) {
            keys << map.add([] {});
        }
        QCOMPARE(map.size(), NotificationActionMap::kMaxEntries);
        QCOMPARE(map.evictedCount(), 4);
    }

    void evictionDropsOldest()
    {
        NotificationActionMap map;
        const QString oldestKey = map.add([] {});
        QString newestKey;
        for (int i = 0; i < NotificationActionMap::kMaxEntries + 2; ++i) {
            newestKey = map.add([] {});
        }
        QVERIFY(!map.contains(oldestKey));
        QVERIFY(map.contains(newestKey));
    }
};

QTEST_MAIN(NotificationActionMapTest)
#include "test_notifymap.moc"
