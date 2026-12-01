#include <catch_amalgamated.hpp>

#include <jewel/core/object.hpp>
#include <jewel/core/ref.hpp>

#include <atomic>
#include <thread>

namespace {

struct DestructionWitness {
    std::atomic<int> count{0};
    std::thread::id thread;
};

class Probe : public jewel::Object {
public:
    ~Probe() override {
        if (witness != nullptr) {
            witness->thread = std::this_thread::get_id();
            witness->count.fetch_add(1, std::memory_order_relaxed);
        }
    }

    DestructionWitness* witness = nullptr;
};

class Node : public jewel::Object {
public:
    ~Node() override {
        if (destructions != nullptr) {
            destructions->fetch_add(1, std::memory_order_relaxed);
        }
    }

    jewel::Ref<Node> strong;
    jewel::WeakRef<Node> weak;
    std::atomic<int>* destructions = nullptr;
};

} // namespace

TEST_CASE("Construction yields exactly one reference", "[object]") {
    auto probe = jewel::Ref<Probe>(new Probe());

    CHECK(probe->refCount() == 1);

    jewel::Ref<Probe> copy = probe;
    CHECK(probe->refCount() == 2);

    probe.reset();
    CHECK(copy->refCount() == 1);
}

TEST_CASE("Objects are destroyed with the last reference", "[object]") {
    DestructionWitness witness;
    {
        auto probe = jewel::Ref<Probe>(new Probe());
        probe->witness = &witness;
        CHECK(witness.count.load() == 0);
    }
    CHECK(witness.count.load() == 1);
}

TEST_CASE("The last reference may be released on another thread", "[object]") {
    DestructionWitness witness;
    std::thread::id workerThread;

    {
        auto probe = jewel::Ref<Probe>(new Probe());
        probe->witness = &witness;

        std::thread worker([ref = std::move(probe), &workerThread]() mutable {
            workerThread = std::this_thread::get_id();
            ref.reset();
        });
        worker.join();
    }

    CHECK(witness.count.load() == 1);
    CHECK(witness.thread == workerThread);
}

TEST_CASE("Debug names identify objects in diagnostics", "[object]") {
    auto probe = jewel::Ref<Probe>(new Probe());

    CHECK(probe->debugName().empty());

    probe->setDebugName("probe-1");
    CHECK(probe->debugName() == "probe-1");
}

TEST_CASE("Cycles keep objects alive until one edge is broken", "[object]") {
    std::atomic<int> destructions{0};

    auto first = jewel::Ref<Node>(new Node());
    auto second = jewel::Ref<Node>(new Node());
    first->destructions = &destructions;
    second->destructions = &destructions;

    first->strong = second;
    second->strong = first;

    Node* rawFirst = first.get();
    first.reset();
    second.reset();

    CHECK(destructions.load() == 0);

    rawFirst->strong.reset();
    CHECK(destructions.load() == 2);
}

TEST_CASE("A weak edge does not keep a cycle alive", "[object]") {
    std::atomic<int> destructions{0};

    auto first = jewel::Ref<Node>(new Node());
    auto second = jewel::Ref<Node>(new Node());
    first->destructions = &destructions;
    second->destructions = &destructions;

    first->strong = second;
    second->weak = jewel::WeakRef<Node>(first);

    first.reset();
    second.reset();

    CHECK(destructions.load() == 2);
}
