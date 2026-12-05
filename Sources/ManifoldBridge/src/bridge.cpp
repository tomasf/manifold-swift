#include <iostream>
#include "manifold/manifold.h"
#include "manifold/cross_section.h"

#ifdef __APPLE__
#include <pthread.h>
#include <oneapi/tbb/task_scheduler_observer.h>
#include <oneapi/tbb/parallel_for.h>
#include <oneapi/tbb/blocked_range.h>
#include <oneapi/tbb/info.h>

namespace {
    // Sets QoS on TBB worker threads to improve scheduling on Apple Silicon.
    // Reduces priority inversion warnings and allows workers to run on P-cores.
    class AppleQoSObserver : public tbb::task_scheduler_observer {
    public:
        AppleQoSObserver() { observe(true); }
        void on_scheduler_entry(bool is_worker) override {
            if (is_worker) {
                pthread_set_qos_class_self_np(QOS_CLASS_USER_INITIATED, 0);
            }
        }
    };

    pthread_once_t qos_once = PTHREAD_ONCE_INIT;
    void doInitQoS() {
        static AppleQoSObserver observer;
        // Pre-warm the TBB thread pool so workers carry User-initiated QoS into
        // all subsequent Manifold operations. Without this, the observer fires only
        // after the OS has already scheduled workers at Default QoS, which is too
        // late to prevent priority inversion warnings on the very first operation.
        int n = tbb::info::default_concurrency();
        tbb::parallel_for(tbb::blocked_range<int>(0, n),
            [](const tbb::blocked_range<int>&) {
                pthread_set_qos_class_self_np(QOS_CLASS_USER_INITIATED, 0);
            }
        );
    }
}

void initializeQoS() {
    pthread_once(&qos_once, doInitQoS);
}
#else
void initializeQoS() {}
#endif

namespace bridge {

// These thin methods exist to bridge between Swift closures and std::function, which does not work automatically yet

manifold::Manifold Warp(const manifold::Manifold& mesh, void(^block)(manifold::vec3&)) {
    return mesh.Warp(block);
}

manifold::CrossSection Warp(const manifold::CrossSection& crossSection, void(^block)(manifold::vec2&)) {
    return crossSection.Warp(block);
}

manifold::Manifold SetProperties(const manifold::Manifold manifold, int numProp, void(^block)(double *newProp, manifold::vec3 position, const double *oldProp)) {
    return manifold.SetProperties(numProp, block);
}

manifold::Manifold LevelSet(double(^block)(manifold::vec3),
                            manifold::Box bounds,
                            double edgeLength,
                            double level,
                            double tolerance,
                            bool canParallel) {
    return manifold::Manifold::LevelSet(block, bounds, edgeLength, level, tolerance, canParallel);
}

std::vector<manifold::Manifold> Split(const manifold::Manifold& manifold, const manifold::Manifold& cutter) {
    auto [first, second] = manifold.Split(cutter);
    return {first, second};
}

std::vector<manifold::Manifold> SplitByPlane(const manifold::Manifold& manifold, manifold::vec3 normal, double originOffset) {
    auto [first, second] = manifold.SplitByPlane(normal, originOffset);
    return {first, second};
}

void Cancel(manifold::ExecutionContext context) {
    context.Cancel();
}

manifold::Manifold FromMeshGL(manifold::ExecutionContext context, const manifold::MeshGL64& mesh) {
    return context.FromMeshGL(mesh);
}

manifold::Manifold Smooth(manifold::ExecutionContext context,
                          const manifold::MeshGL64& mesh,
                          const std::vector<manifold::Smoothness>& sharpenedEdges) {
    return context.Smooth(mesh, sharpenedEdges);
}

manifold::Manifold LevelSet(manifold::ExecutionContext context,
                            double(^block)(manifold::vec3),
                            manifold::Box bounds,
                            double edgeLength,
                            double level,
                            double tolerance,
                            bool canParallel) {
    return context.LevelSet(block, bounds, edgeLength, level, tolerance, canParallel);
}

} // end namespace
