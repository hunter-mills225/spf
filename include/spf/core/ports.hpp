/**
 * @file    ports.hpp
 * @author  Hunter Mills
 * @date    Nov 2026
 * @brief   Define the blocks input/ouput ports
 */

#pragma once

#include <string>
#include <utility>
#include "types/data_types.hpp"

namespace spf {

    class Port {
        public:
            Port(SampleFormat format, std::string name) :
                name_(std::move(name)), format_(format) {}

            virtual ~Port() = default;

            SampleFormat get_format() const noexcept { return format_; }

            const std::string& get_name() const noexcept { return name_;   }

        private:
            std::string name_;
            SampleFormat format_;
    };

    /* TODO: Need to expose input specific data */
    class InputPort : public Port {
        public:
            using Port::Port;
    };

    /* TODO: Need to expose output specific data */
    class OutputPort :public Port {
        public:
            using Port::Port;
    };

}   /* namespace spf */
