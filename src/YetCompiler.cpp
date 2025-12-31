// YetCompiler.cpp - Versión FINAL con orden correcto según MediaTek
#include "YetCompiler.h"
#include "NeuronWrapper.h"
#include <iostream>
#include <cstring>

#define LOG_INFO(msg) std::cout << "[YetCompiler][INFO] " << msg << "\n"
#define LOG_ERROR(msg) std::cerr << "[YetCompiler][ERROR] " << msg << "\n"
#define LOG_SUCCESS(msg) std::cout << "[YetCompiler][SUCCESS] " << msg << "\n"

bool YetCompiler::Compile(NeuronWrapper& wrapper, const YetModel& yet_model) {
    LOG_INFO("========================================");
    LOG_INFO("Starting YET → Neuron compilation...");
    LOG_INFO("========================================");
    LOG_INFO("Tensors: " << yet_model.tensors.size() << ", Ops: " << yet_model.ops.size());
    LOG_INFO("Model inputs: " << yet_model.input_indices.size());
    LOG_INFO("Model outputs: " << yet_model.output_indices.size());

    // Validación inicial
    if (yet_model.tensors.empty()) {
        LOG_ERROR("No tensors in model");
        return false;
    }

    if (yet_model.ops.empty()) {
        LOG_ERROR("No operations in model");
        return false;
    }

    if (yet_model.input_indices.empty()) {
        LOG_ERROR("No input tensors specified");
        return false;
    }

    if (yet_model.output_indices.empty()) {
        LOG_ERROR("No output tensors specified");
        return false;
    }

    // Crear NeuronModel
    neuron_model_ = wrapper.ModelCreate();
    if (!neuron_model_) {
        LOG_ERROR("Failed to create NeuronModel");
        return false;
    }
    LOG_INFO("NeuronModel created successfully");

    // Registrar todos los tensores
    if (!RegisterTensors(wrapper, neuron_model_, yet_model)) {
        LOG_ERROR("Failed to register tensors");
        wrapper.ModelFree(neuron_model_);
        neuron_model_ = nullptr;
        return false;
    }

    // =========================================================================
    // CRÍTICO: Identificar I/O ANTES de agregar operaciones
    // Este es el orden correcto según create_model.cc de MediaTek (línea 47)
    // =========================================================================
    LOG_INFO("========================================");
    LOG_INFO("Identifying model inputs/outputs...");
    LOG_INFO("  Input indices: " << yet_model.input_indices.size() << " tensors");
    LOG_INFO("  Output indices: " << yet_model.output_indices.size() << " tensors");

    int result = wrapper.ModelIdentifyInputsAndOutputs(
        neuron_model_,
        yet_model.input_indices.size(),
        yet_model.input_indices.data(),
        yet_model.output_indices.size(),
        yet_model.output_indices.data()
    );

    if (result != NEURON_NO_ERROR) {
        LOG_ERROR("Failed to identify I/O (error code: " << result << ")");
        wrapper.ModelFree(neuron_model_);
        neuron_model_ = nullptr;
        return false;
    }
    LOG_SUCCESS("I/O identified successfully");

    // =========================================================================
    // AHORA SÍ: Agregar operaciones DESPUÉS de identificar I/O
    // =========================================================================
    LOG_INFO("========================================");
    LOG_INFO("Adding operations...");
    for (size_t i = 0; i < yet_model.ops.size(); ++i) {
        const auto& op = yet_model.ops[i];
        LOG_INFO("Operation[" << i << "]: type=" << static_cast<int>(op.op_type));

        bool success = false;
        switch (op.op_type) {
            case YetOp::BATCH_MATMUL:
                success = EmitBatchMatMul(wrapper, neuron_model_, op);
                break;
            case YetOp::RMS_NORM:
                LOG_ERROR("RMSNorm not yet implemented");
                success = false;
                break;
            default:
                LOG_ERROR("Unknown operation type: " << static_cast<int>(op.op_type));
                success = false;
        }

        if (!success) {
            LOG_ERROR("Failed to emit operation " << i);
            wrapper.ModelFree(neuron_model_);
            neuron_model_ = nullptr;
            return false;
        }
    }
    LOG_SUCCESS("All operations added successfully");

    // =========================================================================
    // Finalizar modelo
    // =========================================================================
    LOG_INFO("========================================");
    LOG_INFO("Finalizing NeuronModel...");
    result = wrapper.ModelFinish(neuron_model_);
    if (result != NEURON_NO_ERROR) {
        LOG_ERROR("Failed to finish model (error code: " << result << ")");
        wrapper.ModelFree(neuron_model_);
        neuron_model_ = nullptr;
        return false;
    }

    LOG_SUCCESS("========================================");
    LOG_SUCCESS("✅ Compilation completed successfully!");
    LOG_SUCCESS("========================================");
    return true;
}

bool YetCompiler::RegisterTensors(NeuronWrapper& wrapper, NeuronModel* model, const YetModel& yet_model) {
    LOG_INFO("========================================");
    LOG_INFO("Registering tensors as operands...");

    for (size_t i = 0; i < yet_model.tensors.size(); ++i) {
        const auto& tensor = yet_model.tensors[i];

        // Validar shape
        if (tensor.shape.empty()) {
            LOG_ERROR("Tensor[" << i << "] has empty shape");
            return false;
        }

        // Calcular número de elementos
        size_t num_elements = 1;
        for (uint32_t dim : tensor.shape) {
            num_elements *= dim;
        }

        LOG_INFO("Tensor[" << i << "]:");
        LOG_INFO("  - Shape: [");
        std::cout << "    ";
        for (size_t d = 0; d < tensor.shape.size(); ++d) {
            if (d > 0) std::cout << " x ";
            std::cout << tensor.shape[d];
        }
        std::cout << "]" << std::endl;
        LOG_INFO("  - Elements: " << num_elements);
        LOG_INFO("  - Dtype: FLOAT32");
        LOG_INFO("  - Has data: " << (tensor.data ? "YES" : "NO"));
        if (tensor.byte_size > 0) {
            LOG_INFO("  - Byte size: " << tensor.byte_size << " ("
                     << (tensor.byte_size / (1024.0 * 1024.0)) << " MB)");
        }

        // Configurar operando
        NeuronOperandType operand_type{};
        operand_type.type = NEURON_TENSOR_FLOAT32;
        operand_type.dimensionCount = static_cast<uint32_t>(tensor.shape.size());
        operand_type.dimensions = const_cast<uint32_t*>(tensor.shape.data());
        operand_type.scale = 0.0f;
        operand_type.zeroPoint = 0;

        // Agregar operando al modelo
        int result = wrapper.ModelAddOperand(model, &operand_type);
        if (result != NEURON_NO_ERROR) {
            LOG_ERROR("Failed to add operand " << i << " (error code: " << result << ")");
            return false;
        }

        // Incrementar contador de operandos
        next_operand_index_++;

        // Si tiene datos constantes (pesos), configurarlos
        if (tensor.data && tensor.byte_size > 0) {
            LOG_INFO("  - Setting constant value...");

            // Validar tamaño
            size_t expected_size = num_elements * sizeof(float);  // FP32 = 4 bytes
            if (tensor.byte_size != expected_size) {
                LOG_ERROR("Size mismatch! Expected " << expected_size
                         << " bytes, got " << tensor.byte_size << " bytes");
                return false;
            }

            result = wrapper.ModelSetOperandValue(
                model,
                static_cast<int32_t>(i),
                tensor.data,
                tensor.byte_size
            );

            if (result != NEURON_NO_ERROR) {
                LOG_ERROR("Failed to set value for operand " << i
                         << " (error code: " << result << ")");
                return false;
            }
            LOG_SUCCESS("  ✓ Constant value set");
        } else {
            LOG_INFO("  - Runtime buffer (will be provided during execution)");
        }
    }

    LOG_SUCCESS("All tensors registered successfully");
    return true;
}

bool YetCompiler::EmitBatchMatMul(NeuronWrapper& wrapper, NeuronModel* model, const YetOp& op) {
    LOG_INFO("----------------------------------------");
    LOG_INFO("Emitting BATCH_MATMUL → usando FULLY_CONNECTED fallback (acelerado en NPU)");

    if (op.input_indices.size() != 2 || op.output_indices.size() != 1) {
        LOG_ERROR("BatchMatMul requiere exactamente 2 inputs y 1 output");
        return false;
    }

    int32_t input_a = op.input_indices[0];   // [1, 512, 1024]
    int32_t input_b = op.input_indices[1];   // [1, 1024, 512]
    int32_t output  = op.output_indices[0];  // [1, 512, 512]

    LOG_INFO("  - Input A: tensor[" << input_a << "]");
    LOG_INFO("  - Input B: tensor[" << input_b << "]");
    LOG_INFO("  - Output C: tensor[" << output << "]");
    LOG_INFO("  - adj_x: " << (op.bmm_params.adj_x ? "true" : "false"));
    LOG_INFO("  - adj_y: " << (op.bmm_params.adj_y ? "true" : "false"));

    // Preparar inputs para FULLY_CONNECTED
    std::vector<int32_t> inputs = {input_a, input_b};

    // Scalars para adj_x y adj_y
    int32_t adj_x_idx = AddScalarBool(wrapper, model, op.bmm_params.adj_x);
    int32_t adj_y_idx = AddScalarBool(wrapper, model, true);  // Siempre transponemos B para obtener A @ B.T
    if (adj_x_idx < 0 || adj_y_idx < 0) {
        LOG_ERROR("Fallo al crear scalar adj");
        return false;
    }

    inputs.push_back(adj_x_idx);
    inputs.push_back(adj_y_idx);

    // Usamos FULLY_CONNECTED (siempre mappable en Dimensity 8300)
    int result = wrapper.ModelAddOperation(
        model,
        NEURON_FULLY_CONNECTED,
        static_cast<uint32_t>(inputs.size()),
        inputs.data(),
        1,
        &output
    );

    if (result == NEURON_NO_ERROR) {
        LOG_SUCCESS("✓ FULLY_CONNECTED fallback agregado → correrá en NPU");
        return true;
    }

    LOG_ERROR("Fallo al agregar FULLY_CONNECTED (error: " << result << ")");
    return false;
}
bool YetCompiler::GetBatchMatMulExtensionType(NeuronWrapper& wrapper, NeuronModel* model, int32_t* out_type) {
    const char* prefixes[] = {
        "com.mediatek.ngraph.epi",       // Principal, del código oficial de MediaTek
        "com.mediatek.general_operation", // Alternativa común
        "android.neuron.oem_operation",   // Otra posible
        nullptr
    };

    for (int i = 0; prefixes[i]; ++i) {
        int result = wrapper.ModelGetExtensionOperationType(
            model,
            prefixes[i],
            "BatchMatMul",  // Nombre exacto de la op en la extensión (del código de MediaTek)
            out_type
        );

        if (result == NEURON_NO_ERROR && *out_type >= 0) {
            LOG_INFO("Found BatchMatMul extension in prefix: " << prefixes[i]);
            return true;
        } else {
            LOG_ERROR("Failed to get BatchMatMul in prefix " << prefixes[i] << " (error: " << result << ")");
        }
    }

    LOG_ERROR("BatchMatMul extension not found in any prefix. Check device firmware or SDK version.");
    return false;
}

// Helper: Agrega un escalar booleano al modelo (sigue patrón de MediaTek)
int32_t YetCompiler::AddScalarBool(NeuronWrapper& wrapper, NeuronModel* model, bool value) {
    NeuronOperandType scalar_type{};
    scalar_type.type = NEURON_BOOL;
    scalar_type.dimensionCount = 0;
    scalar_type.dimensions = nullptr;
    scalar_type.scale = 0.0f;
    scalar_type.zeroPoint = 0;

    // Paso 1: Registrar operando
    int result = wrapper.ModelAddOperand(model, &scalar_type);
    if (result != NEURON_NO_ERROR) {
        LOG_ERROR("Failed to add scalar bool operand (error code: " << result << ")");
        return -1;
    }

    // Paso 2: Obtener índice actual y luego incrementar
    int32_t operand_index = next_operand_index_++;

    // Paso 3: Configurar valor
    result = wrapper.ModelSetOperandValue(model, operand_index, &value, sizeof(bool));
    if (result != NEURON_NO_ERROR) {
        LOG_ERROR("Failed to set scalar bool value (error code: " << result << ")");
        return -1;
    }

    return operand_index;
}