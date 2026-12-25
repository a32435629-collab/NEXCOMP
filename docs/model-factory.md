# NEXCOMP Model Factory

The Model Factory is a native C++20 subsystem owned by NEXCOMP Core. It is designed to create, train, version, connect and orchestrate models without making Python part of the product runtime.

## Current foundation

- `IModel`: common metadata, shape, lifecycle and inference contract.
- `ModelFactoryCore`: in-memory ownership, lookup, duplicate-ID protection and detach/stop.
- `Tensor`: dense row-major CPU tensor with shape validation and checked indexing.
- CPU operations: add, subtract, element-wise multiplication, matrix multiplication, transpose, ReLU and sigmoid.
- Regression tests for tensor arithmetic, shape errors and model lifecycle.

This is the first foundation slice. It does not yet implement automatic differentiation, optimizers, training, neural-network layers, model serialization or GPU execution.

## Planned components

| Component | Responsibility |
|---|---|
| Model Builder | Construct and validate architecture graphs |
| Tensor Engine | Tensor storage, kernels, gradients and CPU/GPU backends |
| Training Engine | Dataset pipelines, loss functions, optimizers and evaluation |
| Model Registry | Metadata, immutable versions and artifact storage |
| Model Runtime | Load, execute, stop and unload models |
| Model Connector | Native and external runtime adapters |
| Model Orchestrator | Compose multiple models into task pipelines |
| Auto Model Discovery | Detect capability gaps and propose candidate models |

## Native model contract

Every backend is adapted to `nexcomp::models::IModel`. The first API uses dense float tensors and explicit input/output shapes. Runtime adapters must validate model inputs and report errors; they must not silently reshape incompatible data.

## Artifact formats

The planned formats are:

- `.nxm`: model manifest/package descriptor.
- `.nxd`: dataset container.
- `.nxw`: tensor weights.
- `.nxcfg`: architecture and training configuration.
- `.nxpack`: distributable package containing a model and required metadata.

Formats will use explicit magic bytes, schema versions, bounded lengths and checksums. Deserialization must validate all lengths before allocation. Downloaded model artifacts are untrusted input.

## Implementation order

1. Model Core and CPU Tensor Engine (current).
2. Tensor gradients, neural-network layers and deterministic numerical tests.
3. Model Builder and a small trainable MLP.
4. Loss functions, optimizers, datasets and training/evaluation loops.
5. Registry, artifact formats and version comparison.
6. Runtime lifecycle, connectors and orchestration.
7. CNN, RNN/LSTM, Transformer and specialized model families.
8. ONNX/GGUF adapters where a compatible native runtime is available.

Large language-model training is an eventual research capability, not a feature implied by this foundation. It requires suitable datasets, memory bandwidth, compute and validation infrastructure.
