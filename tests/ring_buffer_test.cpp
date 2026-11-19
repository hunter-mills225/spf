#include "spf/buffers/ring_buffer.hpp"

#include <cstddef>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <thread>

namespace {

void check(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void test_capacity() {
    for (std::size_t capacity : {0u, 3u}) {
        bool rejected = false;
        try {
            spf::RingBuffer<int> buffer(capacity);
        } catch (const std::invalid_argument&) {
            rejected = true;
        }
        check(rejected, "invalid capacity was accepted");
    }

    spf::RingBuffer<int> buffer(1);
    check(buffer.ring_capacity() == 1, "capacity of one should be supported");
    auto write = buffer.ring_reserve(1);
    check(write.valid && write.first.size() == 1, "single slot should be writable");
    write.first[0] = 42;
    buffer.ring_commit(1);
    auto read = buffer.ring_read(1);
    check(read.valid && read.first.size() == 1 && read.first[0] == 42,
          "single slot should contain the committed sample");
    buffer.ring_release();
}

void test_empty_and_full() {
    spf::RingBuffer<int> buffer(4);
    check(buffer.ring_available() == 0, "new buffer should be empty");
    check(buffer.ring_free_space() == 4, "new buffer should have all slots free");
    check(!buffer.ring_read(1).valid, "empty buffer should reject reads");

    auto write = buffer.ring_reserve(4);
    check(write.valid && write.first.size() == 4 && write.second.empty(),
          "full capacity should fit before the first wrap");
    for (int& sample : write.first) {
        sample = 42;
    }
    check(!buffer.ring_read(1).valid, "reserved samples should be hidden before commit");
    buffer.ring_commit(4);

    check(buffer.ring_available() == 4, "commit should publish all four samples");
    check(buffer.ring_free_space() == 0, "full buffer should have no slots free");
    check(!buffer.ring_reserve(1).valid, "full buffer should reject writes");
    auto read = buffer.ring_read(4);
    check(read.valid && read.size() == 4, "full buffer should support an exact-capacity read");
    check(!buffer.ring_reserve(1).valid, "read slots should remain occupied until release");
    buffer.ring_release();
    check(buffer.ring_available() == 0, "releasing all samples should empty the buffer");
    check(buffer.ring_free_space() == 4, "release should make all slots reusable");
}

void test_reservations() {
    spf::RingBuffer<int> buffer(4);
    check(!buffer.ring_reserve(0).valid, "zero-length write should be rejected");
    check(!buffer.ring_reserve(5).valid, "oversized write should be rejected");
    auto write = buffer.ring_reserve(1);
    check(write.valid && write.first.size() == 1, "write reservation should succeed");
    check(!buffer.ring_reserve(2).valid, "second write reservation should be rejected");
    write.first[0] = 7;
    buffer.ring_commit(1);
    buffer.ring_commit(1);
    check(buffer.ring_available() == 1, "duplicate commit should leave one sample available");

    check(!buffer.ring_read(0).valid, "zero-length read should be rejected");
    check(!buffer.ring_read(2).valid, "read beyond committed data should be rejected");
    auto read = buffer.ring_read(1);
    check(read.valid && read.first.size() == 1 && read.first[0] == 7,
          "first reservation should survive rejection of a second write");
    check(!buffer.ring_read(1).valid, "second read reservation should be rejected");
    buffer.ring_release();
    buffer.ring_release();
    check(buffer.ring_free_space() == 4, "duplicate release should leave four slots free");
}

void test_wraparound() {
    spf::RingBuffer<int> buffer(4);
    auto initial = buffer.ring_reserve(3);
    check(initial.valid && initial.first.size() == 3, "initial write should fit in the first span");
    for (int& sample : initial.first) {
        sample = 0;
    }
    buffer.ring_commit(3);
    check(buffer.ring_read(3).valid, "initial samples should be readable");
    buffer.ring_release();

    auto write = buffer.ring_reserve(4);
    check(write.valid && write.first.size() == 1 && write.second.size() == 3,
          "write should wrap after one slot");
    int next = 1;
    for (auto span : {write.first, write.second}) {
        for (int& sample : span) {
            sample = next++;
        }
    }
    buffer.ring_commit(4);

    auto read = buffer.ring_read(4);
    check(read.valid && read.first.size() == 1 && read.second.size() == 3,
          "read should wrap after one slot");
    int expected = 1;
    for (auto span : {read.first, read.second}) {
        for (int sample : span) {
            check(sample == expected, "wrapped samples should stay in FIFO order");
            ++expected;
        }
    }
    buffer.ring_release();
}

void test_spsc_fifo() {
    spf::RingBuffer<int> buffer(64);
    constexpr int batches = 10000;
    constexpr std::size_t batch_size = 7;

    std::thread producer([&] {
        int next = 0;
        for (int batch = 0; batch < batches; ++batch) {
            auto write = buffer.ring_reserve(batch_size);
            while (!write.valid) {
                std::this_thread::yield();
                write = buffer.ring_reserve(batch_size);
            }
            for (auto span : {write.first, write.second}) {
                for (int& sample : span) {
                    sample = next++;
                }
            }
            buffer.ring_commit(batch_size);
        }
    });

    int expected = 0;
    bool in_order = true;
    for (int batch = 0; batch < batches; ++batch) {
        auto read = buffer.ring_read(batch_size);
        while (!read.valid) {
            std::this_thread::yield();
            read = buffer.ring_read(batch_size);
        }
        in_order &= read.size() == batch_size;
        for (auto span : {read.first, read.second}) {
            for (int sample : span) {
                in_order &= sample == expected;
                ++expected;
            }
        }
        buffer.ring_release();
    }
    producer.join();
    check(in_order, "samples should stay in FIFO order across producer and consumer threads");
    check(buffer.ring_available() == 0, "consumer should drain the buffer");
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: ring_buffer_test <test_case>\n";
        return 1;
    }

    const std::string_view test_case = argv[1];
    try {
        if (test_case == "capacity") {
            test_capacity();
        } else if (test_case == "empty_and_full") {
            test_empty_and_full();
        } else if (test_case == "reservations") {
            test_reservations();
        } else if (test_case == "wraparound") {
            test_wraparound();
        } else if (test_case == "spsc_fifo") {
            test_spsc_fifo();
        } else {
            std::cerr << "Unknown test case: " << test_case << '\n';
            return 1;
        }
    } catch (const std::exception& error) {
        std::cerr << test_case << ": " << error.what() << '\n';
        return 1;
    }
}
