#include "stackchan/events/notify_queue.h"
#include <cassert>
#include <cstdio>

using namespace stackchan::events;

int main()
{
    // Queues while speaking (canSend = false), flushes once listening (canSend = true).
    {
        NotifyQueue q;
        assert(q.empty());
        q.enqueue("The user is cuddling and petting you.", 1000);
        assert(!q.empty());
        assert(q.poll(2000, false).empty());
        assert(q.poll(3000, true) == "The user is cuddling and petting you.");
        assert(q.empty());
        assert(q.poll(4000, true).empty());
    }

    // Latest event replaces earlier queued event (deduplicates repeated strokes).
    {
        NotifyQueue q;
        q.enqueue("first", 1000);
        q.enqueue("second", 1500);
        assert(q.poll(2000, true) == "second");
        assert(q.empty());
    }

    // Expires after kNotifyTtlMs.
    {
        NotifyQueue q;
        q.enqueue("old", 1000);
        assert(q.poll(1000 + kNotifyTtlMs + 1, true).empty());
        assert(q.empty());
    }

    puts("notify_queue_test ok");
    return 0;
}
