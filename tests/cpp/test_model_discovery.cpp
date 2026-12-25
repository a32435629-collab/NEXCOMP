#include "nexcomp/models/model_discovery.hpp"
#include <cassert>
#include <filesystem>
#include <stdexcept>
using namespace nexcomp::models;
int main() {
 const auto root = std::filesystem::temp_directory_path() / "nexcomp_model_discovery_test";
 std::error_code ec; std::filesystem::remove_all(root, ec);
 ModelRegistry registry(root);
 MLP model(4, 8, 2, 17);
 ModelMetadata metadata;
 metadata.id = "source_classifier"; metadata.name = "Source Classifier";
 metadata.task = "code-classification"; metadata.architecture = "MLP";
 metadata.version_major = 1; metadata.version_minor = 2; metadata.version_patch = 0;
 (void)registry.save_mlp(metadata, model);
 AutoModelDiscovery discovery(registry);
 auto found = discovery.discover({"CODE-CLASSIFICATION", "mlp", 4, 2});
 assert(found.satisfied && found.matches.size() == 1);
 assert(found.matches.front().metadata.id == "source_classifier");
 assert(found.matches.front().version == "1.2.0");
 assert(found.matches.front().input_features == 4 && found.matches.front().output_features == 2);
 auto task_only = discovery.discover({"code-classification", "", 0, 0});
 assert(task_only.satisfied && task_only.matches.size() == 1);
 auto missing = discovery.discover({"code-generation", "Sequential", 128, 64});
 assert(!missing.satisfied && missing.matches.empty());
 assert(!missing.gap.empty());
 assert(missing.suggested_architectures.size() == 2);
 bool empty_task_rejected = false;
 try { (void)discovery.discover({"", "", 0, 0}); }
 catch (const std::invalid_argument&) { empty_task_rejected = true; }
 assert(empty_task_rejected);
 std::filesystem::remove_all(root, ec);
 return 0;
}
