CXXFLAGS ?= -O2
EIGEN_CFLAGS ?= $(shell pkg-config --cflags eigen3)
BUILD_DIR := ../build/examples

.PHONY: all sine_gain filter_sin run_sine_gain run_filter_sin clean
all: sine_gain filter_sin

sine_gain: $(BUILD_DIR)/sine_gain
filter_sin: $(BUILD_DIR)/filter_sin

run_sine_gain: sine_gain
	cd $(BUILD_DIR) && ./sine_gain

run_filter_sin: filter_sin
	cd $(BUILD_DIR) && ./filter_sin

clean:
	$(RM) $(BUILD_DIR)/sine_gain $(BUILD_DIR)/filter_sin \
	    $(BUILD_DIR)/sine_gain.d $(BUILD_DIR)/filter_sin.d

$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/sine_gain: sine_gain.cpp | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++20 -I../include -MMD -MP $< -o $@

$(BUILD_DIR)/filter_sin: filter_sin.cpp | $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -std=c++20 -I../include $(EIGEN_CFLAGS) -MMD -MP $< -o $@

-include $(BUILD_DIR)/sine_gain.d $(BUILD_DIR)/filter_sin.d
