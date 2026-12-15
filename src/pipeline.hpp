#pragma once
#include <cstddef>
#include <utility>

namespace yolo {
// Only one inference in flight. The CPU can read and then refill the other
// slot while the accelerator owns the current one.
template <class Load, class Start, class Finish, class Emit>
size_t pipeline(Load load, Start start, Finish finish, Emit emit) {
    unsigned current = 0, other = 1;
    size_t count = 0;
    if (!load(current))
        return 0;
    while (true) {
        start(current);
        if (count)
            emit(other, count);
        const bool more = load(other);
        finish(current);
        ++count;
        if (!more) {
            emit(current, count);
            return count;
        }
        std::swap(current, other);
    }
}

// Separate networks allow the next frame to queue before the current wait.

template <class Load, class Start, class Finish, class Emit>
size_t queued_pipeline(Load load, Start start, Finish finish, Emit emit) {
    if (!load(0))
        return 0;
    start(0);
    size_t n = 0;
    unsigned i = 0;
    for (;;) {
        bool more = load(i ^ 1);
        if (more)
            start(i ^ 1);
        finish(i);
        emit(i, ++n);
        if (!more)
            return n;
        i ^= 1;
    }
}
} // namespace yolo
