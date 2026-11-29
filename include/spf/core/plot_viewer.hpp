/**
 * @file    plot_viewer.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   ImPlot viewer. Construct, run, and destroy it on the main thread.
 */

#pragma once

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <functional>
#include <iostream>
#include <string>
#include <stdexcept>
#include <type_traits>
#include <vector>
#include <unsupported/Eigen/FFT>
#include <bit>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "implot.h"
#include "spf/core/types/type_traits.hpp"
#include "spf/sink/time_sink.hpp"
#include "spf/sink/freq_sink.hpp"

namespace spf {

    namespace details {
        inline const char* configure_glfw_context() {
            glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);

        #if defined(__APPLE__)
            glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
            glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
            glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
            return "#version 150";
        #else
            glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
            return "#version 130";
        #endif
        }

        inline void glfw_error_callback(int error, const char* description) {
            std::cerr << "GLFW error " << error << ": " << description << '\n';
        }
    }

    class PlotViewer {
        public:
            PlotViewer() {
                glfwSetErrorCallback(details::glfw_error_callback);
                if (!glfwInit())
                    throw std::runtime_error("Could not initialize GLFW");

                try {
                    const char* glsl_version = details::configure_glfw_context();
                    window_ = glfwCreateWindow(800, 450, "Signal Viewer", nullptr, nullptr);
                    if (!window_)
                        throw std::runtime_error("Could not create GLFW window");

                    glfwMakeContextCurrent(window_);
                    glfwSwapInterval(1);

                    IMGUI_CHECKVERSION();
                    imgui_context_ = ImGui::CreateContext();
                    implot_context_ = ImPlot::CreateContext();
                    ImGui::StyleColorsDark();

                    glfw_backend_initialized_ = ImGui_ImplGlfw_InitForOpenGL(window_, true);
                    if (!glfw_backend_initialized_)
                        throw std::runtime_error("Could not initialize the ImGui GLFW backend");
                    opengl_backend_initialized_ = ImGui_ImplOpenGL3_Init(glsl_version);
                    if (!opengl_backend_initialized_)
                        throw std::runtime_error("Could not initialize the ImGui OpenGL backend");
                } catch (...) {
                    shutdown();
                    throw;
                }
            }

            ~PlotViewer() { shutdown(); }

            PlotViewer(const PlotViewer&) = delete;
            PlotViewer& operator=(const PlotViewer&) = delete;

            template <typename T>
            void register_time_plot(TimePlot<T>& sink, bool scroll = false) {
                static_assert(is_supported_sample_v<T>, "Unsupported time plot sample type");
                // The graph owns the sink while the viewer uses this callback.
                time_plots_.emplace_back(
                    [&sink, name = sink.get_name(), scroll, previous_count = std::size_t{0}](float height) mutable {
                        draw_time_plot(sink, scroll, previous_count, name, height);
                    });
            }

            template <typename T>
            void register_freq_plot(FreqPlot<T>& sink) {
                static_assert(is_supported_sample_v<T>, "Unsupported time plot sample type");
                // The graph owns the sink while the viewer uses this callback.
                freq_plots_.emplace_back(
                    [&sink, name = sink.get_name(), fs = sink.get_fs(), nsamp = sink.get_nsamp()](float height) mutable {
                        draw_freq_plot(sink, name, fs, nsamp, height);
                    });
            }

            void run() {
                while (!glfwWindowShouldClose(window_)) {
                    glfwPollEvents();

                    ImGui_ImplOpenGL3_NewFrame();
                    ImGui_ImplGlfw_NewFrame();
                    ImGui::NewFrame();

                    const auto* viewport = ImGui::GetMainViewport();
                    ImGui::SetNextWindowPos(viewport->WorkPos);
                    ImGui::SetNextWindowSize(viewport->WorkSize);

                    if (ImGui::Begin("Signal viewer", nullptr, ImGuiWindowFlags_NoDecoration |
                                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings) &&
                        (!time_plots_.empty() || !freq_plots_.empty())) {
                        const float spacing = ImGui::GetStyle().ItemSpacing.y;
                        const auto plot_count = static_cast<float>(time_plots_.size() + freq_plots_.size());
                        const float available_height = ImGui::GetContentRegionAvail().y - spacing * (plot_count - 1.0f);
                        const float height = std::max(1.0f, available_height / plot_count);
                        draw_plot(height);
                    }
                    ImGui::End();

                    ImGui::Render();
                    int framebuffer_width, framebuffer_height;
                    glfwGetFramebufferSize(window_, &framebuffer_width, &framebuffer_height);
                    glViewport(0, 0, framebuffer_width, framebuffer_height);
                    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
                    glClear(GL_COLOR_BUFFER_BIT);
                    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

                    glfwSwapBuffers(window_);
                }
            }

        private:
            GLFWwindow* window_ = nullptr;
            ImGuiContext* imgui_context_ = nullptr;
            ImPlotContext* implot_context_ = nullptr;
            bool glfw_backend_initialized_ = false;
            bool opengl_backend_initialized_ = false;
            std::vector<std::function<void(float)>> time_plots_;
            std::vector<std::function<void(float)>> freq_plots_;

            void shutdown() noexcept {
                if (opengl_backend_initialized_)
                    ImGui_ImplOpenGL3_Shutdown();
                if (glfw_backend_initialized_)
                    ImGui_ImplGlfw_Shutdown();
                if (implot_context_)
                    ImPlot::DestroyContext(implot_context_);
                if (imgui_context_)
                    ImGui::DestroyContext(imgui_context_);
                if (window_)
                    glfwDestroyWindow(window_);
                glfwTerminate();
            }

            void draw_plot(float height) {
                for (const auto& draw : time_plots_) {
                    draw(height);
                }
                for (const auto& draw : freq_plots_) {
                    draw(height);
                }
            }

            template <typename T>
            static void draw_time_plot(TimePlot<T>& sink, bool scroll, std::size_t& previous_count,
                                       const std::string& name, float height) {
                if (!ImPlot::BeginPlot(name.c_str(), ImVec2(-1, height))) {
                    return;
                }

                const auto samples = sink.get_snapshot();
                // Refit as samples arrive, then let the user adjust the axes.
                const auto axis_flags = !samples.empty() && samples.size() != previous_count
                    ? ImPlotAxisFlags_AutoFit : ImPlotAxisFlags_None;
                ImPlot::SetupAxes("Sample", "Amplitude", scroll ? ImPlotAxisFlags_None : axis_flags, axis_flags);
                if (scroll) {
                    // ImPlot needs a nonzero axis range even for a one-sample window.
                    const auto last_index = std::max(1.0, static_cast<double>(sink.get_nsamp() - 1));
                    ImPlot::SetupAxisLimits(ImAxis_X1, 0.0, last_index, ImPlotCond_Always);
                }
                if (!samples.empty())
                    draw_samples(samples);
                previous_count = samples.size();
                ImPlot::EndPlot();
            }

            template <typename T>
            static void draw_freq_plot(FreqPlot<T>& sink, const std::string& name, float fs, std::size_t nsamp, float height) {
                const auto samples = sink.get_snapshot();
                if (samples.size() != nsamp)
                    return;

                if (!ImPlot::BeginPlot(name.c_str(), ImVec2(-1, height))) {
                    return;
                }
                // Refit as samples arrive, then let the user adjust the axes.
                const auto axis_flags = ImPlotAxisFlags_None;
                ImPlot::SetupAxes("Frequency (Hz)", "dB", ImPlotAxisFlags_None, axis_flags);
                if (!samples.empty())
                    draw_freq_samples(samples, fs);
                ImPlot::EndPlot();
            }

            template <typename T>
            static void draw_samples(const std::vector<T>& samples) {
                const auto count = static_cast<int>(samples.size());
                if constexpr (sample_format_v<T> == SampleFormat::complex64 ||
                              sample_format_v<T> == SampleFormat::complex128) {
                    using Scalar = typename T::value_type;
                    std::vector<Scalar> in_phase;
                    std::vector<Scalar> quadrature;
                    in_phase.reserve(samples.size());
                    quadrature.reserve(samples.size());
                    for (const auto& sample : samples) {
                        in_phase.push_back(sample.real());
                        quadrature.push_back(sample.imag());
                    }
                    ImPlot::PlotLine("I", in_phase.data(), count);
                    ImPlot::PlotLine("Q", quadrature.data(), count);
                } else if constexpr (std::is_floating_point_v<T>) {
                    ImPlot::PlotLine("Signal", samples.data(), count);
                } else {
                    // SPF and ImPlot can use different integer aliases on different platforms.
                    const std::vector<double> values(samples.begin(), samples.end());
                    ImPlot::PlotLine("Signal", values.data(), count);
                }
            }

            template <typename T>
            static void draw_freq_samples(const std::vector<T>& samples, double fs) {
                const auto count = samples.size();
                if (!std::has_single_bit(count)) {
                    throw std::invalid_argument("FFT size must be a power of two");
                }

                /* FFT and FFT shift */
                const std::vector<std::complex<double>> fft_input(samples.begin(), samples.end());
                std::vector<std::complex<double>> spectrum_nat;
                std::vector<double> spectrum;
                spectrum.resize(count);
                Eigen::FFT<double> fft;
                fft.fwd(spectrum_nat, fft_input);
                constexpr double magnitude_floor = 1e-8;
                const auto half = count / 2;
                for (std::size_t i = 0; i < count; i++) {
                    const auto magnitude = std::abs(spectrum_nat[(i + half) % count]) / count;
                    spectrum[i] = 20.0 * std::log10(std::max(magnitude, magnitude_floor));
                }

                const double bin_width = fs / count;
                const double first_frequency = -static_cast<double>(half) * bin_width;
                ImPlot::PlotLine("Signal", spectrum.data(), static_cast<int>(count), bin_width, first_frequency);
            }
        };
}
