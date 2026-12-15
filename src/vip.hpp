#pragma once
#include "detection.hpp"
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <new>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vip_lite.h>

namespace yolo {
inline void checked(int rc, const char *op) {
    if (rc)
        throw std::runtime_error(std::string(op) + " returned " + std::to_string(rc));
}
#define VIP_CALL(call) checked((call), #call)
struct Runtime {
    Runtime() {
        VIP_CALL(vip_init());
    }
    Runtime(const Runtime &) = delete;
    ~Runtime() {
        vip_destroy();
    }
};
struct Buffer {
    vip_buffer handle{};
    void *ptr{};
    void *host{};
    Buffer() = default;
    Buffer(const Buffer &) = delete;
    void create(vip_network network, bool input, unsigned i) {
        vip_buffer_create_params_t spec{};
        spec.memory_type = VIP_BUFFER_MEMORY_TYPE_DEFAULT;
        auto query = input ? vip_query_input : vip_query_output;
        VIP_CALL(query(network, i, VIP_BUFFER_PROP_DATA_FORMAT, &spec.data_format));
        VIP_CALL(query(network, i, VIP_BUFFER_PROP_NUM_OF_DIMENSION, &spec.num_of_dims));
        VIP_CALL(query(network, i, VIP_BUFFER_PROP_SIZES_OF_DIMENSION, spec.sizes));
        VIP_CALL(query(network, i, VIP_BUFFER_PROP_QUANT_FORMAT, &spec.quant_format));
        const unsigned expected[] = {input ? 3u : unsigned(cells[i % 3]),
                                     input ? 640u : (i < 3 ? 4u : 80u),
                                     input ? unsigned(input_h) : 1u, 1u};
        if (spec.quant_format != 0 ||
            spec.data_format != (input ? VIP_BUFFER_FORMAT_UINT8 : VIP_BUFFER_FORMAT_FP32) ||
            spec.num_of_dims > 4 || spec.num_of_dims < (input ? 3u : 2u))
            throw std::runtime_error("Expected RGB UINT8 input and six FP32 output tensors");
        for (unsigned axis = 0; axis < spec.num_of_dims; ++axis)
            if (spec.sizes[axis] != expected[axis])
                throw std::runtime_error("Incompatible tensor layout");
        const char *mode = std::getenv("A7Z_HOST_OUTPUTS");
        if (!input && mode && std::strcmp(mode, "1") == 0) {
            // Give each imported output its own pages until VIPLite releases it.
            const long page = sysconf(_SC_PAGESIZE);
            if (page <= 0)
                throw std::runtime_error("Cannot determine page size");
            const size_t bytes = expected[0] * expected[1] * sizeof(float);
            const size_t size = (bytes + page - 1) / page * page;
            host = std::aligned_alloc(page, size);
            if (!host)
                throw std::bad_alloc();
            std::memset(host, 0, size);
            spec.memory_type = VIP_BUFFER_MEMORY_TYPE_HOST;
            VIP_CALL(vip_create_buffer_from_handle(&spec, host, size, &handle));
            VIP_CALL(vip_flush_buffer(handle, VIP_BUFFER_OPER_TYPE_FLUSH));
        } else {
            VIP_CALL(vip_create_buffer(&spec, sizeof spec, &handle));
        }
        ptr = vip_map_buffer(handle);
        if (!ptr)
            throw std::runtime_error("Cannot map NPU buffer");
    }
    ~Buffer() {
        if (ptr)
            vip_unmap_buffer(handle);
        if (handle)
            vip_destroy_buffer(handle);
        std::free(host);
    }
};

// A Runtime must outlive all networks.
template <size_t Slots> class NetworkRunner {
    struct Slot {
        Buffer in, out[6];
    };
    // Destroy network before buffers, and buffers before the VIP runtime.
    std::vector<char> model;
    Slot slots[Slots];
    struct Network {
        vip_network handle{};
        bool prepared = false, running = false;
        ~Network() {
            if (running)
                vip_wait_network(handle);
            if (prepared)
                vip_finish_network(handle);
            if (handle)
                vip_destroy_network(handle);
        }
    } net;

  public:
    explicit NetworkRunner(const char *path) {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        const auto bytes = file.tellg();
        if (!file || bytes <= 0 || bytes > 268435456)
            throw std::runtime_error("Missing or invalid NBG file");
        model.resize(size_t(bytes));
        file.seekg(0);
        if (!file.read(model.data(), bytes))
            throw std::runtime_error("Incomplete NBG file");
        VIP_CALL(vip_create_network(model.data(), model.size(), VIP_CREATE_NETWORK_FROM_MEMORY,
                                    &net.handle));
        unsigned ni = 0, no = 0;
        VIP_CALL(vip_query_network(net.handle, VIP_NETWORK_PROP_INPUT_COUNT, &ni));
        VIP_CALL(vip_query_network(net.handle, VIP_NETWORK_PROP_OUTPUT_COUNT, &no));
        if (ni != 1 || no != 6)
            throw std::runtime_error("Expected one input and six outputs");
        for (auto &slot : slots) {
            slot.in.create(net.handle, true, 0);
            std::fill_n(static_cast<uint8_t *>(slot.in.ptr), side * input_h * 3, 114);
            for (unsigned i = 0; i < 6; ++i)
                slot.out[i].create(net.handle, false, i);
        }
        VIP_CALL(vip_prepare_network(net.handle));
        net.prepared = true;
    }
    void load(unsigned i, const uint8_t *bgr) {
        auto &input = slots[i].in;
        prepare(bgr, static_cast<uint8_t *>(input.ptr));
        VIP_CALL(vip_flush_buffer(input.handle, VIP_BUFFER_OPER_TYPE_FLUSH));
    }
    void start(unsigned i) {
        auto &s = slots[i];
        VIP_CALL(vip_set_input(net.handle, 0, s.in.handle));
        for (unsigned j = 0; j < 6; ++j)
            VIP_CALL(vip_set_output(net.handle, j, s.out[j].handle));
        VIP_CALL(vip_trigger_network(net.handle));
        net.running = true;
    }
    void finish() {
        int result = vip_wait_network(net.handle);
        net.running = false;
        checked(result, "vip_wait_network");
    }
    TensorSet outputs(unsigned i) {
        TensorSet result{};
        for (unsigned j = 0; j < 6; ++j) {
            auto &b = slots[i].out[j];
            VIP_CALL(vip_flush_buffer(b.handle, VIP_BUFFER_OPER_TYPE_INVALIDATE));
            result[j] = static_cast<const float *>(b.ptr);
        }
        return result;
    }
};
#undef VIP_CALL
} // namespace yolo
