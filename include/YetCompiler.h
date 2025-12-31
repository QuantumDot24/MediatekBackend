// YetCompiler.h
#ifndef YADRA_MTK_YET_COMPILER_H
#define YADRA_MTK_YET_COMPILER_H

#include <cstdint>
#include <vector>
#include <string>

class NeuronWrapper;
struct NeuronModel;

struct YetTensor {
    std::vector<uint32_t> shape;
    enum Type { FLOAT32 = 0 } dtype;
    void* data = nullptr;
    size_t byte_size = 0;
};

struct YetOp {
    enum Type {
        UNKNOWN = -1,
        RMS_NORM = 0,
        BATCH_MATMUL = 1
    } op_type = UNKNOWN;

    std::vector<int32_t> input_indices;
    std::vector<int32_t> output_indices;

    struct BatchMatMulParams {
        bool adj_x = false;
        bool adj_y = false;
    } bmm_params;
};

struct YetModel {
    std::vector<YetTensor> tensors;
    std::vector<YetOp> ops;
    std::vector<int32_t> input_indices;
    std::vector<int32_t> output_indices;
};

class YetCompiler {
public:
    bool Compile(NeuronWrapper& wrapper, const YetModel& yet_model);
    NeuronModel* GetNeuronModel() const { return neuron_model_; }

private:
    bool RegisterTensors(NeuronWrapper& wrapper, NeuronModel* model, const YetModel& yet_model);
    bool EmitBatchMatMul(NeuronWrapper& wrapper, NeuronModel* model, const YetOp& op);
    bool GetBatchMatMulExtensionType(NeuronWrapper& wrapper, NeuronModel* model, int32_t* out_type);

    // Helper para agregar operandos escalares (sigue patrón de MediaTek)
    int32_t AddScalarBool(NeuronWrapper& wrapper, NeuronModel* model, bool value);

    NeuronModel* neuron_model_ = nullptr;
    int32_t next_operand_index_ = 0;  // ✅ Contador de operandos
};

#endif