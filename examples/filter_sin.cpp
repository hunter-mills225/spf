#include "spf/core/flow_graph.hpp"
#include "spf/filter/window.hpp"
#include "spf/stream/sin_generator.hpp"
#include "spf/math/add.hpp"
#include "spf/filter/filter_design.hpp"
#include "spf/dsp/fir_filter.hpp"
#include "spf/io/file_sink.hpp"

#include <iostream>
#include <memory>

int main() {
    using Sample = spf::float32;
    using spf::FlowStatus;

    double fs = 96000;
    double fpass = 20000;
    double fstop = 30000;
    double pb_ripple_db = 2;
    double sb_atten_db = 80;
    double f0 = 10000;
    double f1 = 25000;
    double f2 = 40000;

    spf::filter::FIRSpecs fir_specs = {fs, fpass, fstop, pb_ripple_db, sb_atten_db};
    spf::filter::FIRDesign design = design_lowpass(fir_specs, spf::filter::WindowType::Hanning);
    std::vector<Sample> taps(design.taps.begin(), design.taps.end());

    spf::FlowGraph graph;

    /* Add all blocks */
    if (graph.add_block(std::make_unique<spf::SinGenerator<Sample>>(
            "pass_sin", fs, f0, 1.0f, 0.0f, fs)) != FlowStatus::Success)
        return -1;

    if (graph.add_block(std::make_unique<spf::SinGenerator<Sample>>(
            "transition_sin", fs, f1, 1.0f, 0.0f, fs)) != FlowStatus::Success)
        return -1;

    if (graph.add_block(std::make_unique<spf::SinGenerator<Sample>>(
            "stop_sin", fs, f2, 1.0f, 0.0f, fs)) != FlowStatus::Success)
        return -1;

    if (graph.add_block(std::make_unique<spf::Add<Sample>>("adder", 3)) != FlowStatus::Success)
        return -1;

    if (graph.add_block(std::make_unique<spf::FirFilter<Sample>>("fir_filter", taps))
            != FlowStatus::Success)
        return -1;

    if (graph.add_block(std::make_unique<spf::FileSink<Sample>>("sink", "filter_sin.bin"))
            != FlowStatus::Success)
        return -1;

    std::cout << "hello" << std::endl;

    /* Connect all blocks */
    if (graph.add_connection<Sample>("pass_sin", 0, "adder", 0) != FlowStatus::Success)
        return -1;

    if (graph.add_connection<Sample>("transition_sin", 0, "adder", 1) != FlowStatus::Success)
        return -1;

    if (graph.add_connection<Sample>("stop_sin", 0, "adder", 2) != FlowStatus::Success)
        return -1;

    if (graph.add_connection<Sample>("adder", 0, "fir_filter", 0) != FlowStatus::Success)
        return -1;

    if (graph.add_connection<Sample>("fir_filter", 0, "sink", 0) != FlowStatus::Success)
        return -1;

    std::cout << "hello" << std::endl;

    if (graph.run().status != spf::ProcessStatus::Success) {
        return 1;
    }

    std::cout << "Filtered samples at filter_sin.bin" << std::endl;
}
