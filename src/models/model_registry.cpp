#include "nexcomp/models/model_registry.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace nexcomp::models {
namespace {

constexpr std::uint32_t kSchemaVersion = 1;
constexpr std::uint64_t kMaxArtifactBytes = 512ULL * 1024ULL * 1024ULL;
constexpr std::uint64_t kMaxTensorElements = 64ULL * 1024ULL * 1024ULL;
constexpr std::uint32_t kMaxStringBytes = 1024U * 1024U;

using Bytes = std::vector<std::uint8_t>;

void put_u32(Bytes& out, std::uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>(value >> (i * 8)));
}
void put_u64(Bytes& out, std::uint64_t value) {
    for (unsigned i = 0; i < 8; ++i) out.push_back(static_cast<std::uint8_t>(value >> (i * 8)));
}
void put_string(Bytes& out, const std::string& value) {
    if (value.size() > kMaxStringBytes) throw std::runtime_error("Registry string exceeds limit");
    put_u32(out, static_cast<std::uint32_t>(value.size()));
    out.insert(out.end(), value.begin(), value.end());
}
void put_tensor(Bytes& out, const Tensor& tensor) {
    if (tensor.rank() > 8 || tensor.size() > kMaxTensorElements)
        throw std::runtime_error("Tensor exceeds registry limits");
    put_u32(out, static_cast<std::uint32_t>(tensor.rank()));
    for (const auto dimension : tensor.shape()) put_u64(out, dimension);
    put_u64(out, tensor.size());
    for (const float value : tensor.values()) put_u32(out, std::bit_cast<std::uint32_t>(value));
}

class Reader {
public:
    explicit Reader(const Bytes& bytes) : bytes_(bytes) {}
    std::uint32_t u32() {
        require(4); std::uint32_t v = 0;
        for (unsigned i = 0; i < 4; ++i) v |= static_cast<std::uint32_t>(bytes_[position_++]) << (i * 8);
        return v;
    }
    std::uint64_t u64() {
        require(8); std::uint64_t v = 0;
        for (unsigned i = 0; i < 8; ++i) v |= static_cast<std::uint64_t>(bytes_[position_++]) << (i * 8);
        return v;
    }
    std::string string() {
        const auto size = u32();
        if (size > kMaxStringBytes) throw std::runtime_error("Registry string exceeds limit");
        require(size);
        std::string value(bytes_.begin() + static_cast<std::ptrdiff_t>(position_),
                          bytes_.begin() + static_cast<std::ptrdiff_t>(position_ + size));
        position_ += size;
        return value;
    }
    Tensor tensor() {
        const auto rank = u32();
        if (rank == 0 || rank > 8) throw std::runtime_error("Invalid tensor rank in registry");
        std::vector<std::size_t> shape;
        shape.reserve(rank);
        std::uint64_t expected = 1;
        for (std::uint32_t i = 0; i < rank; ++i) {
            const auto dim = u64();
            if (dim == 0 || dim > kMaxTensorElements || expected > kMaxTensorElements / dim)
                throw std::runtime_error("Tensor dimensions exceed registry limits");
            expected *= dim;
            shape.push_back(static_cast<std::size_t>(dim));
        }
        const auto count = u64();
        if (count != expected || count > kMaxTensorElements)
            throw std::runtime_error("Tensor element count mismatch");
        if (count > remaining() / 4) throw std::runtime_error("Truncated tensor payload");
        std::vector<float> values;
        values.reserve(static_cast<std::size_t>(count));
        for (std::uint64_t i = 0; i < count; ++i)
            values.push_back(std::bit_cast<float>(u32()));
        return Tensor(std::move(shape), std::move(values));
    }
    void finish() const {
        if (position_ != bytes_.size()) throw std::runtime_error("Unexpected trailing registry data");
    }
private:
    const Bytes& bytes_;
    std::size_t position_{0};
    void require(std::uint64_t count) const {
        if (count > bytes_.size() - position_) throw std::runtime_error("Truncated registry artifact");
    }
    std::size_t remaining() const noexcept { return bytes_.size() - position_; }
};

std::uint64_t checksum(const Bytes& bytes) noexcept {
    std::uint64_t hash = 14695981039346656037ULL;
    for (const auto byte : bytes) { hash ^= byte; hash *= 1099511628211ULL; }
    return hash;
}

void write_artifact(const std::filesystem::path& path, const std::array<char, 8>& magic,
                    const Bytes& payload) {
    if (payload.size() > kMaxArtifactBytes) throw std::runtime_error("Registry artifact exceeds size limit");
    const auto temporary = path.string() + ".tmp";
    std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
    if (!stream) throw std::runtime_error("Cannot create registry artifact: " + temporary);
    stream.write(magic.data(), static_cast<std::streamsize>(magic.size()));
    Bytes header;
    put_u32(header, kSchemaVersion);
    put_u64(header, payload.size());
    put_u64(header, checksum(payload));
    stream.write(reinterpret_cast<const char*>(header.data()), static_cast<std::streamsize>(header.size()));
    if (!payload.empty())
        stream.write(reinterpret_cast<const char*>(payload.data()), static_cast<std::streamsize>(payload.size()));
    stream.close();
    if (!stream) throw std::runtime_error("Failed writing registry artifact: " + temporary);
    std::error_code ec;
    std::filesystem::rename(temporary, path, ec);
    if (ec) {
        std::filesystem::remove(temporary);
        throw std::runtime_error("Cannot commit registry artifact: " + ec.message());
    }
}

Bytes read_artifact(const std::filesystem::path& path, const std::array<char, 8>& magic) {
    std::error_code ec;
    const auto file_size = std::filesystem::file_size(path, ec);
    if (ec || file_size < 28 || file_size > kMaxArtifactBytes + 28)
        throw std::runtime_error("Invalid registry artifact size: " + path.string());
    std::ifstream stream(path, std::ios::binary);
    if (!stream) throw std::runtime_error("Cannot open registry artifact: " + path.string());
    std::array<char, 8> actual{};
    stream.read(actual.data(), static_cast<std::streamsize>(actual.size()));
    if (actual != magic) throw std::runtime_error("Registry artifact magic mismatch");
    Bytes header(20);
    stream.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(header.size()));
    if (!stream) throw std::runtime_error("Truncated registry header");
    Reader header_reader(header);
    const auto schema = header_reader.u32();
    const auto payload_size = header_reader.u64();
    const auto expected_checksum = header_reader.u64();
    header_reader.finish();
    if (schema != kSchemaVersion) throw std::runtime_error("Unsupported registry schema version");
    if (payload_size != file_size - 28 || payload_size > kMaxArtifactBytes)
        throw std::runtime_error("Registry payload length mismatch");
    Bytes payload(static_cast<std::size_t>(payload_size));
    if (!payload.empty()) stream.read(reinterpret_cast<char*>(payload.data()), static_cast<std::streamsize>(payload.size()));
    if (!stream || checksum(payload) != expected_checksum)
        throw std::runtime_error("Registry checksum mismatch or truncated payload");
    return payload;
}

std::string version_string(const ModelMetadata& metadata) {
    return std::to_string(metadata.version_major) + "." +
        std::to_string(metadata.version_minor) + "." + std::to_string(metadata.version_patch);
}
void validate_component(const std::string& value, const char* label) {
    if (value.empty() || value == "." || value == ".." || value.size() > 128)
        throw std::invalid_argument(std::string("Invalid ") + label);
    for (const unsigned char c : value)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.'))
            throw std::invalid_argument(std::string("Unsafe character in ") + label);
}
std::filesystem::path version_path(const std::filesystem::path& root,
                                   const std::string& id, const std::string& version) {
    validate_component(id, "model id");
    validate_component(version, "model version");
    return root / id / version;
}

constexpr std::array<char, 8> kManifestMagic{'N','X','M','A','N','I','F','1'};
constexpr std::array<char, 8> kConfigMagic{'N','X','C','F','G','0','0','1'};
constexpr std::array<char, 8> kWeightsMagic{'N','X','W','E','I','G','H','1'};

} // namespace

ModelRegistry::ModelRegistry(std::filesystem::path root) : root_(std::move(root)) {
    if (root_.empty()) throw std::invalid_argument("Model registry root cannot be empty");
}

std::filesystem::path ModelRegistry::save_mlp(const ModelMetadata& metadata, const MLP& model) const {
    validate_component(metadata.id, "model id");
    if (metadata.name.empty() || metadata.architecture != "MLP")
        throw std::invalid_argument("Registry requires a named MLP model");
    const auto destination = version_path(root_, metadata.id, version_string(metadata));
    if (std::filesystem::exists(destination))
        throw std::runtime_error("Model versions are immutable; version already exists");
    const auto staging = destination.string() + ".staging";
    std::error_code ec;
    std::filesystem::remove_all(staging, ec);
    std::filesystem::create_directories(staging);

    try {
        Bytes manifest;
        put_string(manifest, metadata.id); put_string(manifest, metadata.name);
        put_string(manifest, metadata.task); put_string(manifest, metadata.architecture);
        put_u32(manifest, metadata.version_major); put_u32(manifest, metadata.version_minor);
        put_u32(manifest, metadata.version_patch);
        write_artifact(staging / "model.nxm", kManifestMagic, manifest);

        Bytes config;
        put_u64(config, model.input_features());
        put_u64(config, model.hidden_features());
        put_u64(config, model.output_features());
        write_artifact(staging / "model.nxcfg", kConfigMagic, config);

        const auto parameters = model.parameters();
        if (parameters.size() != 4) throw std::runtime_error("Unexpected MLP parameter layout");
        Bytes weights;
        put_u32(weights, static_cast<std::uint32_t>(parameters.size()));
        for (const auto* parameter : parameters) put_tensor(weights, parameter->data());
        write_artifact(staging / "model.nxw", kWeightsMagic, weights);

        std::filesystem::create_directories(destination.parent_path());
        std::filesystem::rename(staging, destination);
    } catch (...) {
        std::filesystem::remove_all(staging, ec);
        throw;
    }
    return destination;
}

RegisteredMLP ModelRegistry::load_mlp(const std::string& model_id, const std::string& version) const {
    const auto directory = version_path(root_, model_id, version);
    const auto manifest_bytes = read_artifact(directory / "model.nxm", kManifestMagic);
    Reader manifest(manifest_bytes);
    ModelMetadata metadata;
    metadata.id = manifest.string(); metadata.name = manifest.string();
    metadata.task = manifest.string(); metadata.architecture = manifest.string();
    metadata.version_major = manifest.u32(); metadata.version_minor = manifest.u32();
    metadata.version_patch = manifest.u32(); manifest.finish();
    if (metadata.id != model_id || version_string(metadata) != version || metadata.architecture != "MLP")
        throw std::runtime_error("Model manifest identity or architecture mismatch");

    const auto config_bytes = read_artifact(directory / "model.nxcfg", kConfigMagic);
    Reader config(config_bytes);
    const auto input = config.u64(), hidden = config.u64(), output = config.u64();
    config.finish();
    if (input == 0 || hidden == 0 || output == 0 ||
        input > kMaxTensorElements || hidden > kMaxTensorElements || output > kMaxTensorElements)
        throw std::runtime_error("Invalid MLP dimensions in model config");

    const auto weights_bytes = read_artifact(directory / "model.nxw", kWeightsMagic);
    Reader weights(weights_bytes);
    if (weights.u32() != 4) throw std::runtime_error("Unexpected MLP weight count");
    std::array<Tensor, 4> tensors{weights.tensor(), weights.tensor(), weights.tensor(), weights.tensor()};
    weights.finish();
    if (tensors[0].shape() != std::vector<std::size_t>{static_cast<std::size_t>(input), static_cast<std::size_t>(hidden)} ||
        tensors[1].shape() != std::vector<std::size_t>{static_cast<std::size_t>(hidden)} ||
        tensors[2].shape() != std::vector<std::size_t>{static_cast<std::size_t>(hidden), static_cast<std::size_t>(output)} ||
        tensors[3].shape() != std::vector<std::size_t>{static_cast<std::size_t>(output)})
        throw std::runtime_error("MLP weight shapes do not match architecture config");

    auto model = std::make_unique<MLP>(static_cast<std::size_t>(input),
        static_cast<std::size_t>(hidden), static_cast<std::size_t>(output), 1);
    auto parameters = model->parameters();
    for (std::size_t i = 0; i < parameters.size(); ++i)
        parameters[i]->set_data(std::move(tensors[i]));
    return {std::move(metadata), std::move(model), directory};
}

std::vector<std::string> ModelRegistry::versions(const std::string& model_id) const {
    validate_component(model_id, "model id");
    std::vector<std::string> result;
    const auto directory = root_ / model_id;
    if (!std::filesystem::exists(directory)) return result;
    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        if (entry.is_directory() && std::filesystem::is_regular_file(entry.path() / "model.nxm"))
            result.push_back(entry.path().filename().string());
    }
    std::sort(result.begin(), result.end());
    return result;
}

} // namespace nexcomp::models
