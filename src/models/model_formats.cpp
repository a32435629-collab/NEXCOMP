#include "nexcomp/models/model_formats.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace nexcomp::models {
namespace {
using Bytes = std::vector<std::uint8_t>;
constexpr std::uint32_t kSchema = 1;
constexpr std::uint64_t kMaxFileBytes = 512ULL * 1024ULL * 1024ULL;
constexpr std::uint64_t kMaxDatasetElements = 64ULL * 1024ULL * 1024ULL;
constexpr std::array<char,8> kDatasetMagic{'N','X','D','A','T','A','0','1'};
constexpr std::array<char,8> kPackageMagic{'N','X','P','A','C','K','0','1'};
constexpr std::array<std::string_view,3> kModelFiles{
    "model.nxm", "model.nxcfg", "model.nxw"};

void put_u32(Bytes& b, std::uint32_t v) {
    for (unsigned i=0;i<4;++i) b.push_back(static_cast<std::uint8_t>(v>>(i*8)));
}
void put_u64(Bytes& b, std::uint64_t v) {
    for (unsigned i=0;i<8;++i) b.push_back(static_cast<std::uint8_t>(v>>(i*8)));
}
std::uint64_t hash_bytes(const Bytes& b) {
    std::uint64_t h=14695981039346656037ULL;
    for (const auto v:b) { h^=v; h*=1099511628211ULL; }
    return h;
}
class Reader {
public:
    explicit Reader(const Bytes& bytes): bytes_(bytes) {}
    std::uint32_t u32() {
        require(4); std::uint32_t v=0;
        for(unsigned i=0;i<4;++i) v|=static_cast<std::uint32_t>(bytes_[pos_++])<<(i*8);
        return v;
    }
    std::uint64_t u64() {
        require(8); std::uint64_t v=0;
        for(unsigned i=0;i<8;++i) v|=static_cast<std::uint64_t>(bytes_[pos_++])<<(i*8);
        return v;
    }
    Bytes bytes(std::uint64_t n) {
        require(n);
        Bytes result(bytes_.begin()+static_cast<std::ptrdiff_t>(pos_),
                     bytes_.begin()+static_cast<std::ptrdiff_t>(pos_+n));
        pos_+=static_cast<std::size_t>(n); return result;
    }
    void finish() const {
        if(pos_!=bytes_.size()) throw std::runtime_error("Unexpected trailing format data");
    }
    std::size_t remaining() const noexcept { return bytes_.size()-pos_; }
private:
    const Bytes& bytes_; std::size_t pos_{0};
    void require(std::uint64_t n) const {
        if(n>bytes_.size()-pos_) throw std::runtime_error("Truncated model format data");
    }
};
Bytes read_all(const std::filesystem::path& path) {
    std::error_code ec; const auto size=std::filesystem::file_size(path,ec);
    if(ec || size<28 || size>kMaxFileBytes+28) throw std::runtime_error("Invalid model format file size");
    std::ifstream in(path,std::ios::binary);
    if(!in) throw std::runtime_error("Cannot open model format file");
    Bytes data(static_cast<std::size_t>(size));
    in.read(reinterpret_cast<char*>(data.data()),static_cast<std::streamsize>(data.size()));
    if(!in) throw std::runtime_error("Cannot read model format file");
    return data;
}
void write_envelope(const std::filesystem::path& path,const std::array<char,8>& magic,const Bytes& payload) {
    if(payload.size()>kMaxFileBytes) throw std::runtime_error("Model format payload exceeds size limit");
    Bytes data; data.reserve(28+payload.size());
    data.insert(data.end(),magic.begin(),magic.end()); put_u32(data,kSchema);
    put_u64(data,payload.size()); put_u64(data,hash_bytes(payload));
    data.insert(data.end(),payload.begin(),payload.end());
    auto temp=path; temp += ".tmp";
    std::filesystem::create_directories(path.parent_path().empty()?std::filesystem::path("."):path.parent_path());
    {
        std::ofstream out(temp,std::ios::binary|std::ios::trunc);
        if(!out) throw std::runtime_error("Cannot create model format file");
        out.write(reinterpret_cast<const char*>(data.data()),static_cast<std::streamsize>(data.size()));
        out.close(); if(!out) { std::filesystem::remove(temp); throw std::runtime_error("Model format write failed"); }
    }
    std::error_code ec; std::filesystem::rename(temp,path,ec);
    if(ec) { std::filesystem::remove(temp); throw std::runtime_error("Cannot commit model format file: "+ec.message()); }
}
Bytes read_envelope(const std::filesystem::path& path,const std::array<char,8>& magic) {
    const auto data=read_all(path);
    if(!std::equal(magic.begin(),magic.end(),data.begin())) throw std::runtime_error("Model format magic mismatch");
    Bytes header(data.begin()+8,data.begin()+28); Reader hr(header);
    if(hr.u32()!=kSchema) throw std::runtime_error("Unsupported model format schema");
    const auto length=hr.u64(), expected_hash=hr.u64(); hr.finish();
    if(length!=data.size()-28) throw std::runtime_error("Model format length mismatch");
    Bytes payload(data.begin()+28,data.end());
    if(hash_bytes(payload)!=expected_hash) throw std::runtime_error("Model format checksum mismatch");
    return payload;
}
void put_tensor(Bytes& out,const Tensor& tensor) {
    if(tensor.rank()!=2 || tensor.size()>kMaxDatasetElements)
        throw std::invalid_argument("Dataset tensors must be rank-2 and within element limits");
    put_u32(out,2); put_u64(out,tensor.shape()[0]); put_u64(out,tensor.shape()[1]);
    put_u64(out,tensor.size());
    for(float value:tensor.values()) put_u32(out,std::bit_cast<std::uint32_t>(value));
}
Tensor read_tensor(Reader& reader) {
    if(reader.u32()!=2) throw std::runtime_error("Dataset tensor rank must be two");
    const auto rows=reader.u64(), cols=reader.u64(), count=reader.u64();
    if(!rows||!cols||rows>kMaxDatasetElements||cols>kMaxDatasetElements ||
       rows>kMaxDatasetElements/cols || count!=rows*cols || count>reader.remaining()/4)
        throw std::runtime_error("Invalid dataset tensor dimensions");
    std::vector<float> values; values.reserve(static_cast<std::size_t>(count));
    for(std::uint64_t i=0;i<count;++i) values.push_back(std::bit_cast<float>(reader.u32()));
    return Tensor({static_cast<std::size_t>(rows),static_cast<std::size_t>(cols)},std::move(values));
}
Bytes read_file_bytes(const std::filesystem::path& path) {
    std::error_code ec; const auto n=std::filesystem::file_size(path,ec);
    if(ec || n==0 || n>kMaxFileBytes) throw std::runtime_error("Invalid model artifact in package");
    std::ifstream in(path,std::ios::binary); if(!in) throw std::runtime_error("Cannot read model artifact");
    Bytes data(static_cast<std::size_t>(n));
    in.read(reinterpret_cast<char*>(data.data()),static_cast<std::streamsize>(data.size()));
    if(!in) throw std::runtime_error("Truncated model artifact");
    return data;
}
void write_file_bytes(const std::filesystem::path& path,const Bytes& data) {
    std::ofstream out(path,std::ios::binary|std::ios::trunc);
    if(!out) throw std::runtime_error("Cannot extract model artifact");
    out.write(reinterpret_cast<const char*>(data.data()),static_cast<std::streamsize>(data.size()));
    out.close(); if(!out) throw std::runtime_error("Model artifact extraction failed");
}
} // namespace

void DatasetFile::save(const std::filesystem::path& path,const Dataset& dataset) {
    Bytes payload; put_tensor(payload,dataset.inputs()); put_tensor(payload,dataset.targets());
    write_envelope(path,kDatasetMagic,payload);
}
Dataset DatasetFile::load(const std::filesystem::path& path) {
    const auto payload=read_envelope(path,kDatasetMagic); Reader reader(payload);
    auto inputs=read_tensor(reader); auto targets=read_tensor(reader); reader.finish();
    return Dataset(std::move(inputs),std::move(targets));
}

void ModelPackage::pack_directory(const std::filesystem::path& directory,
                                  const std::filesystem::path& package_path) {
    if(!std::filesystem::is_directory(directory)) throw std::invalid_argument("Model package source must be a directory");
    Bytes payload; put_u32(payload,static_cast<std::uint32_t>(kModelFiles.size()));
    for(const auto name:kModelFiles) {
        const auto file=directory/std::string(name);
        if(!std::filesystem::is_regular_file(file)) throw std::runtime_error("Missing model package artifact: "+std::string(name));
        const auto bytes=read_file_bytes(file);
        put_u32(payload,static_cast<std::uint32_t>(name.size()));
        payload.insert(payload.end(),name.begin(),name.end());
        put_u64(payload,bytes.size()); payload.insert(payload.end(),bytes.begin(),bytes.end());
        if(payload.size()>kMaxFileBytes) throw std::runtime_error("Model package exceeds size limit");
    }
    write_envelope(package_path,kPackageMagic,payload);
}
std::filesystem::path ModelPackage::unpack(const std::filesystem::path& package_path,
                                           const std::filesystem::path& destination) {
    if(destination.empty() || std::filesystem::exists(destination))
        throw std::invalid_argument("Package destination must be a new directory");
    const auto payload=read_envelope(package_path,kPackageMagic); Reader reader(payload);
    if(reader.u32()!=kModelFiles.size()) throw std::runtime_error("Unexpected model package artifact count");
    std::vector<std::pair<std::string,Bytes>> files;
    for(std::size_t i=0;i<kModelFiles.size();++i) {
        const auto name_length=reader.u32();
        if(name_length>64 || name_length>reader.remaining()) throw std::runtime_error("Invalid package filename length");
        const auto raw=reader.bytes(name_length);
        const std::string name(raw.begin(),raw.end());
        if(name!=kModelFiles[i]) throw std::runtime_error("Unexpected or unsafe package artifact name");
        const auto size=reader.u64();
        if(!size || size>kMaxFileBytes || size>reader.remaining()) throw std::runtime_error("Invalid package artifact size");
        files.emplace_back(name,reader.bytes(size));
    }
    reader.finish();
    auto staging=destination; staging += ".staging";
    if(std::filesystem::exists(staging)) throw std::runtime_error("Package staging directory already exists");
    std::filesystem::create_directories(staging);
    try {
        for(const auto& [name,bytes]:files) write_file_bytes(staging/name,bytes);
        std::error_code ec; std::filesystem::rename(staging,destination,ec);
        if(ec) throw std::runtime_error("Cannot publish unpacked model package: "+ec.message());
    } catch(...) {
        std::error_code ignored; std::filesystem::remove_all(staging,ignored); throw;
    }
    return destination;
}
} // namespace nexcomp::models
