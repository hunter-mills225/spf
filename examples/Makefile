CXXFLAGS ?= -O2
EIGEN_CFLAGS ?= $(shell pkg-config --cflags eigen3)
BUILD_DIR := ../build/examples
PLOT_BUILD_DIR := ../build/plots

.PHONY: all sine_gain filter_sin plot_sine plot_decimation run_sine_gain run_filter_sin run_plot_sine run_plot_decimation clean
all: sine_gain filter_sin

sine_gain: $(BUILD_DIR)/sine_gain
filter_sin: $(BUILD_DIR)/filter_sin

plot_sine plot_decimation:
	cmake -S .. -B $(PLOT_BUILD_DIR) -DSPF_BUILD_PLOTS=ON
	cmake --build $(PLOT_BUILD_DIR) --target $@

run_sine_gain: sine_gain
	cd $(BUILD_DIR) && ./sine_gain

run_filter_sin: filter_sin
	cd $(BUILD_DIR) && ./filter_sin

run_plot_sine: plot_sine
	cd $(PLOT_BUILD_DIR)/examples && ./plot_sine

run_plot_decimation: plot_decimation
	cd $(PLOT_BUILD_DIR)/examples && ./plot_decimation

clean:
	$(RM) $(BUILD_DIR)/sine_gain $(BUILD_DIR)/filter_sin \
	    $(BUILD_DIR)/sine_gain.d $(BUILD_DIR)/filter_sin.d \
	    $(PLOT_BUILD_DIR)/examples/plot_sine $(PLOT_BUILD_DIR)/examples/plot_decimation

$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/sine_gain: sine_gain.cpp | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++20 -I../include -MMD -MP $< -o $@

$(BUILD_DIR)/filter_sin: filter_sin.cpp | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++20 -I../include $(EIGEN_CFLAGS) -MMD -MP $< -o $@

-include $(BUILD_DIR)/sine_gain.d $(BUILD_DIR)/filter_sin.d
