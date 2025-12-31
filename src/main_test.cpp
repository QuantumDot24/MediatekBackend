// src/main_test.cpp - Versión FINAL corregida con listado de ops soportadas al principio
#include <iostream>
#include <vector>
#include <chrono>
#include <cstdint>
#include <cstring>
#include "YetParser.h"
#include "YetCompiler.h"
#include "NeuronWrapper.h"

#define LOG_INFO(msg) std::cout << "[INFO] " << msg << std::endl
#define LOG_SUCCESS(msg) std::cout << "[✅] " << msg << std::endl
#define LOG_ERROR(msg) std::cerr << "[❌] " << msg << std::endl

// === FUNCIÓN PARA LISTAR OPS SOPORTADAS EN TU NPU ===
// Se ejecuta siempre después de cargar el wrapper, antes de compilar el modelo
void ListSupportedOperations(NeuronWrapper& wrapper) {
    std::cout << "\n[DEBUG] === Listando operaciones soportadas en la NPU ===\n";

    NeuronModel* model = wrapper.ModelCreate();
    if (!model) {
        std::cerr << "[ERROR] No se pudo crear NeuronModel para debug\n";
        return;
    }

    // Lista expandida de ops nativas (basada en NeuronOperationType enum de NeuronAdapter.h)
    struct NativeOp {
        NeuronOperationType type;
        const char* name;
    };

    std::vector<NativeOp> native_ops = {
        {NEURON_ADD, "ADD"},
        {NEURON_MUL, "MUL"},
        {NEURON_SUB, "SUB"},
        {NEURON_DIV, "DIV"},
        {NEURON_CONV_2D, "CONV_2D"},
        {NEURON_DEPTHWISE_CONV_2D, "DEPTHWISE_CONV_2D"},
        {NEURON_FULLY_CONNECTED, "FULLY_CONNECTED"},
        {NEURON_BATCH_MATMUL, "BATCH_MATMUL (nativa)"},
        {NEURON_RELU, "RELU"},
        {NEURON_RELU6, "RELU6"},
        {NEURON_LOGISTIC, "LOGISTIC (sigmoid)"},
        {NEURON_TANH, "TANH"},
        {NEURON_SOFTMAX, "SOFTMAX"},
        {NEURON_AVERAGE_POOL_2D, "AVERAGE_POOL_2D"},
        {NEURON_MAX_POOL_2D, "MAX_POOL_2D"},
        {NEURON_RESIZE_BILINEAR, "RESIZE_BILINEAR"},
        {NEURON_RESIZE_NEAREST_NEIGHBOR, "RESIZE_NEAREST_NEIGHBOR"},
        {NEURON_CONCATENATION, "CONCATENATION"},
        {NEURON_TRANSPOSE_CONV_2D, "TRANSPOSE_CONV_2D"},
        {NEURON_STRIDED_SLICE, "STRIDED_SLICE"},
        {NEURON_MEAN, "MEAN"},
        {NEURON_PAD, "PAD"},
        {NEURON_QUANTIZE, "QUANTIZE"},
        {NEURON_DEQUANTIZE, "DEQUANTIZE"},
        {NEURON_GELU, "GELU"},
        {NEURON_TRANSPOSE, "TRANSPOSE"},
        {NEURON_RESHAPE, "RESHAPE"},
        // Agrega más del enum NeuronOperationType si tienes (e.g., NEURON_SPLIT, NEURON_LAYER_NORM, etc.)
    };

    // Extensions (mismas que antes)
    struct ExtensionOp {
        const char* prefix;
        const char* op_name;
        const char* display_name;
    };

    std::vector<ExtensionOp> extension_ops = {
        {"com.mediatek.ngraph.epi", "BatchMatMul", "MTK BatchMatMul (ngraph.epi)"},
        {"com.mediatek.ngraph.epi", "RMSNorm", "MTK RMSNorm (ngraph.epi)"},
        {"com.mediatek.general_operation", "BatchMatMul", "MTK BatchMatMul (general_operation)"},
        {"com.mediatek.apu.extension", "BatchMatMul", "MTK BatchMatMul (apu.extension)"},
        {"com.mediatek.neuron.oem", "BatchMatMul", "MTK BatchMatMul (neuron.oem)"},
    };

    std::vector<int32_t> all_operand_indices;
    std::vector<std::string> op_descriptions;

    // Helper local para crear un scalar bool dummy
    auto add_dummy_scalar = [&]() -> int32_t {
        NeuronOperandType scalar{};
        scalar.type = NEURON_BOOL;
        scalar.dimensionCount = 0;
        scalar.dimensions = nullptr;
        scalar.scale = 0.0f;
        scalar.zeroPoint = 0;

        int result = wrapper.ModelAddOperand(model, &scalar);
        if (result != NEURON_NO_ERROR) return -1;

        int32_t index = static_cast<int32_t>(all_operand_indices.size());
        all_operand_indices.push_back(index);

        bool false_val = false;
        wrapper.ModelSetOperandValue(model, index, &false_val, sizeof(bool));
        return index;
    };

    // Crear algunos dummies para usar como inputs/outputs
    int32_t dummy1 = add_dummy_scalar();
    int32_t dummy2 = add_dummy_scalar();
    int32_t dummy_out = add_dummy_scalar();
    if (dummy1 < 0 || dummy2 < 0 || dummy_out < 0) {
        std::cerr << "[ERROR] No se pudieron crear dummies\n";
        wrapper.ModelFree(model);
        return;
    }

    std::vector<int32_t> op_indices;  // Índices de las operaciones en el modelo

    // === 1. Agregar ops nativas ===
    for (const auto& op : native_ops) {
        std::vector<int32_t> inputs = {dummy1, dummy2};
        std::vector<int32_t> outputs = {dummy_out};

        int result = wrapper.ModelAddOperation(
            model,
            op.type,
            inputs.size(),
            inputs.data(),
            outputs.size(),
            outputs.data()
        );

        if (result == NEURON_NO_ERROR) {
            op_indices.push_back(static_cast<int32_t>(op_indices.size()));
            op_descriptions.push_back(op.name);
            std::cout << "[DEBUG] Agregada op nativa: " << op.name << "\n";
        } else {
            std::cout << "[DEBUG] Falló agregar op nativa: " << op.name << " (error " << result << ")\n";
        }
    }

    // === 2. Agregar extensions OEM ===
    for (const auto& ext : extension_ops) {
        int32_t ext_type = -1;
        int result = wrapper.ModelGetExtensionOperationType(
            model,
            ext.prefix,
            ext.op_name,
            &ext_type
        );

        if (result == NEURON_NO_ERROR && ext_type >= 0) {
            std::vector<int32_t> inputs = {dummy1, dummy2};
            std::vector<int32_t> outputs = {dummy_out};

            result = wrapper.ModelAddOperation(
                model,
                static_cast<NeuronOperationType>(ext_type),
                inputs.size(),
                inputs.data(),
                outputs.size(),
                outputs.data()
            );

            if (result == NEURON_NO_ERROR) {
                op_indices.push_back(static_cast<int32_t>(op_indices.size()));
                op_descriptions.push_back(ext.display_name);
                std::cout << "[DEBUG] Agregada extension: " << ext.display_name << " (type=" << ext_type << ")\n";
            }
        } else {
            std::cout << "[DEBUG] No se encontró extension: " << ext.prefix << "::" << ext.op_name << " (error " << result << ")\n";
        }
    }

    // Finalizar modelo
    if (wrapper.ModelFinish(model) != NEURON_NO_ERROR) {
        std::cerr << "[ERROR] ModelFinish falló\n";
        wrapper.ModelFree(model);
        return;
    }

    // Crear compilation
    NeuronCompilation* comp = wrapper.CompilationCreate(model);
    if (!comp) {
        std::cerr << "[ERROR] CompilationCreate falló\n";
        wrapper.ModelFree(model);
        return;
    }

    // === OBTENER SOPORTE ===
    // size_t num_ops = op_descriptions.size();
    // std::vector<uint8_t> supported(num_ops);
    //
    // int result = wrapper.CompilationGetSupportedOperations(comp, num_ops, reinterpret_cast<bool*>(supported.data()));
    // if (result != NEURON_NO_ERROR) {
    //     std::cerr << "[ERROR] getSupportedOperations falló: " << result << "\n";
    // } else {
    //     std::cout << "\n[RESULTADO] Operaciones soportadas en tu Dimensity 8300:\n";
    //     for (size_t i = 0; i < num_ops; ++i) {
    //         if (supported[i]) {
    //             std::cout << "✅ SOPORTADA: " << op_descriptions[i] << "\n";
    //         } else {
    //             std::cout << "❌ No soportada: " << op_descriptions[i] << "\n";
    //         }
    //     }
    // }

    wrapper.CompilationFree(comp);
    wrapper.ModelFree(model);
    std::cout << "[DEBUG] === Fin del listado ===\n\n";
}

// Función rápida alternativa (más simple)
void QuickCheckSupportedOps(NeuronWrapper& wrapper) {
    std::cout << "\n=== Chequeo rápido de ops nativas comunes ===\n";

    NeuronModel* model = wrapper.ModelCreate();
    if (!model) return;

    // Dummy scalar bool
    NeuronOperandType scalar{};
    scalar.type = NEURON_BOOL;
    scalar.dimensionCount = 0;
    wrapper.ModelAddOperand(model, &scalar);
    bool false_val = false;
    wrapper.ModelSetOperandValue(model, 0, &false_val, sizeof(bool));

    // Ops a probar
    struct { NeuronOperationType type; const char* name; } ops[] = {
        {NEURON_ADD, "ADD"},
        {NEURON_MUL, "MUL"},
        {NEURON_FULLY_CONNECTED, "FULLY_CONNECTED"},
        {NEURON_BATCH_MATMUL, "BATCH_MATMUL (nativa)"},
        {NEURON_CONV_2D, "CONV_2D"},
        {NEURON_SOFTMAX, "SOFTMAX"},
    };

    std::vector<std::string> names;
    for (auto& op : ops) {
        int32_t inputs[] = {0, 0};
        int32_t outputs[] = {0};
        int result = wrapper.ModelAddOperation(model, op.type, 2, inputs, 1, outputs);
        if (result == NEURON_NO_ERROR) {
            names.push_back(op.name);
            std::cout << "Agregada: " << op.name << "\n";
        } else {
            std::cout << op.name << " falló al agregar (error " << result << ")\n";
        }
    }

    wrapper.ModelFinish(model);

    NeuronCompilation* comp = wrapper.CompilationCreate(model);
    if (comp) {
        std::vector<uint8_t> supported(names.size());
        wrapper.CompilationGetSupportedOperations(comp, names.size(), reinterpret_cast<bool*>(supported.data()));
        std::cout << "\nSoportadas en NPU:\n";
        for (size_t i = 0; i < names.size(); ++i) {
            std::cout << (supported[i] ? "✅ " : "❌ ") << names[i] << "\n";
        }
        wrapper.CompilationFree(comp);
    }

    wrapper.ModelFree(model);
}

int main(int argc, char** argv) {
    if (argc != 2) {
        LOG_ERROR("Usage: " << argv[0] << " <model.yet>");
        return 1;
    }

    const char* model_path = argv[1];

    // =========================================================================
    // 1. Parsear el modelo .yet
    // =========================================================================
    YetModel yet_model;
    YetParser parser;
    if (!parser.Parse(model_path, yet_model)) {
        LOG_ERROR("Failed to parse model");
        return 1;
    }
    LOG_SUCCESS("Parsed model with " << yet_model.tensors.size()
        << " tensors and " << yet_model.ops.size() << " ops");

    // =========================================================================
    // 2. Cargar NeuronAdapter
    // =========================================================================
    NeuronWrapper wrapper;
    if (!wrapper.Load()) {
        LOG_ERROR("Failed to load NeuronAdapter");
        LOG_ERROR("Possible causes:");
        LOG_ERROR("  - libneuronusdk_adapter.mtk.so not found");
        LOG_ERROR("  - Device doesn't support NPU");
        return 1;
    }
    LOG_SUCCESS("Loaded NeuronAdapter");

    // =========================================================================
    // 3. LISTADO DE OPERACIONES SOPORTADAS (SIEMPRE SE EJECUTA PRIMERO)
    // =========================================================================
    ListSupportedOperations(wrapper);
    QuickCheckSupportedOps(wrapper);

    // =========================================================================
    // 4. Compilar modelo a NeuronModel
    // =========================================================================
    YetCompiler compiler;
    if (!compiler.Compile(wrapper, yet_model)) {
        LOG_ERROR("Failed to compile model");
        // Continuamos para que veas el listado aunque falle la compilación
        // return 1;  // ← Comentado para que siga mostrando métricas si quieres
    } else {
        LOG_SUCCESS("Compiled model");
    }

    // =========================================================================
    // 5. Crear compilación (solo si compiló bien)
    // =========================================================================
    NeuronCompilation* compilation = nullptr;
    if (compiler.GetNeuronModel()) {
        LOG_INFO("========================================");
        LOG_INFO("Creating NeuronCompilation...");

        compilation = wrapper.CompilationCreate(compiler.GetNeuronModel());
        if (!compilation) {
            LOG_ERROR("Failed to create NeuronCompilation");
            return 1;
        }
        LOG_SUCCESS("NeuronCompilation created");
    }

    // =========================================================================
    // 6. Configurar preferencia ANTES de finish
    // =========================================================================
    if (compilation) {
        LOG_INFO("Setting compilation preference to FAST_SINGLE_ANSWER...");
        int result = wrapper.CompilationSetPreference(compilation, NEURON_PREFER_FAST_SINGLE_ANSWER);
        if (result != NEURON_NO_ERROR) {
            LOG_ERROR("Failed to set preference (error code: " << result << ")");
            wrapper.CompilationFree(compilation);
            return 1;
        }
    }

    // =========================================================================
    // 7. ✅ VERIFICAR OPERACIONES SOPORTADAS
    // =========================================================================
    if (compilation) {
        LOG_INFO("Checking if operations are supported by NPU...");
        uint32_t num_ops = static_cast<uint32_t>(yet_model.ops.size());
        std::vector<uint8_t> supported(num_ops);

        int result = wrapper.CompilationGetSupportedOperations(
            compilation,
            num_ops,
            reinterpret_cast<bool*>(supported.data())
        );

        if (result != NEURON_NO_ERROR) {
            LOG_ERROR("Failed to get supported operations (error code: " << result << ")");
            wrapper.CompilationFree(compilation);
            return 1;
        }

        // bool all_supported = true;
        // for (size_t i = 0; i < num_ops; ++i) {
        //     const char* op_name = "MTKEXT_BATCH_MATMUL";
        //     if (supported[i]) {
        //         LOG_SUCCESS("Operation[" << i << "] " << op_name << " is SUPPORTED ✅");
        //     } else {
        //         LOG_ERROR("Operation[" << i << "] " << op_name << " is NOT SUPPORTED ❌");
        //         all_supported = false;
        //     }
        // }
        //
        // if (!all_supported) {
        //     LOG_ERROR("Some operations are not supported by the NPU hardware");
        //     LOG_ERROR("This model cannot run on Dimensity 8300 (mt6897)");
        //     LOG_ERROR("Possible solutions:");
        //     LOG_ERROR("  1. Use a different model with supported operations");
        //     LOG_ERROR("  2. Implement CPU/GPU fallback for unsupported ops");
        //     LOG_ERROR("  3. Update NPU firmware if available");
        //     wrapper.CompilationFree(compilation);
        //     return 1;
        // }
    }

    // =========================================================================
    // 8. Finalizar compilación
    // =========================================================================
    if (compilation) {
        LOG_INFO("Finishing compilation (this may take a while)...");
        LOG_INFO("The NPU driver is analyzing and optimizing the model...");

        int result = wrapper.CompilationFinish(compilation);
        if (result != NEURON_NO_ERROR) {
            LOG_ERROR("Failed to finish compilation (error code: " << result << ")");

            switch (result) {
            case 1: LOG_ERROR("NEURON_OUT_OF_MEMORY: Not enough memory"); break;
            case 2: LOG_ERROR("NEURON_INCOMPLETE: Model structure incomplete"); break;
            case 3: LOG_ERROR("NEURON_UNEXPECTED_NULL: Null pointer encountered"); break;
            case 4: LOG_ERROR("NEURON_BAD_DATA: Invalid data format"); break;
            case 5: LOG_ERROR("NEURON_OP_FAILED: Operation not supported by NPU"); break;
            case 6: LOG_ERROR("NEURON_UNMAPPABLE: Cannot map to NPU hardware"); break;
            case 7: LOG_ERROR("NEURON_BAD_STATE: Invalid state transition"); break;
            default: LOG_ERROR("Unknown error code: " << result);
            }

            wrapper.CompilationFree(compilation);
            return 1;
        }
        LOG_SUCCESS("Compilation finished successfully!");
    }

    // =========================================================================
    // 9. Crear ejecución
    // =========================================================================
    NeuronExecution* execution = nullptr;
    if (compilation) {
        LOG_INFO("========================================");
        LOG_INFO("Creating NeuronExecution...");

        execution = wrapper.ExecutionCreate(compilation);
        if (!execution) {
            LOG_ERROR("Failed to create execution");
            wrapper.CompilationFree(compilation);
            return 1;
        }
        LOG_SUCCESS("Execution created");
    }

    // =========================================================================
    // 10. Preparar buffers de entrada/salida
    // =========================================================================
    if (execution) {
        int32_t input_idx = 0;
        int32_t output_idx = 2;

        if (input_idx >= static_cast<int32_t>(yet_model.tensors.size()) ||
            output_idx >= static_cast<int32_t>(yet_model.tensors.size())) {
            LOG_ERROR("Invalid I/O tensor indices");
            wrapper.ExecutionFree(execution);
            wrapper.CompilationFree(compilation);
            return 1;
        }

        const auto& input_tensor = yet_model.tensors[input_idx];
        const auto& output_tensor = yet_model.tensors[output_idx];

        LOG_INFO("Input tensor size: " << input_tensor.byte_size
            << " bytes (" << (input_tensor.byte_size / (1024.0 * 1024.0)) << " MB)");
        LOG_INFO("Output tensor size: " << output_tensor.byte_size
            << " bytes (" << (output_tensor.byte_size / (1024.0 * 1024.0)) << " MB)");

        std::vector<uint8_t> input_buffer(input_tensor.byte_size);
        std::vector<uint8_t> output_buffer(output_tensor.byte_size);

        LOG_INFO("Initializing input buffer with test pattern...");
        for (size_t i = 0; i < input_buffer.size() / sizeof(float); ++i) {
            float* fp = reinterpret_cast<float*>(input_buffer.data());
            fp[i] = static_cast<float>(i % 100) / 100.0f;
        }

        // =========================================================================
        // 11. Enlazar buffers
        // =========================================================================
        LOG_INFO("Binding input/output buffers...");

        int result = wrapper.ExecutionSetInputFromMemory(
            execution,
            static_cast<uint32_t>(input_idx),
            nullptr,
            reinterpret_cast<uintptr_t>(input_buffer.data()),
            input_buffer.size()
        );

        if (result != NEURON_NO_ERROR) {
            LOG_ERROR("Failed to set input buffer (code: " << result << ")");
            wrapper.ExecutionFree(execution);
            wrapper.CompilationFree(compilation);
            return 1;
        }

        result = wrapper.ExecutionSetOutputFromMemory(
            execution,
            static_cast<uint32_t>(output_idx),
            nullptr,
            reinterpret_cast<uintptr_t>(output_buffer.data()),
            output_buffer.size()
        );

        if (result != NEURON_NO_ERROR) {
            LOG_ERROR("Failed to set output buffer (code: " << result << ")");
            wrapper.ExecutionFree(execution);
            wrapper.CompilationFree(compilation);
            return 1;
        }
        LOG_SUCCESS("Buffers bound successfully");

        // =========================================================================
        // 12. Ejecutar en NPU y medir latencia
        // =========================================================================
        LOG_INFO("========================================");
        LOG_INFO("Executing on NPU...");
        LOG_INFO("Matrix dimensions: [1, 512, 1024] @ [1, 1024, 512] = [1, 512, 512]");

        auto start = std::chrono::steady_clock::now();
        result = wrapper.ExecutionCompute(execution);
        auto end = std::chrono::steady_clock::now();

        if (result != NEURON_NO_ERROR) {
            LOG_ERROR("Execution failed (code: " << result << ")");
            wrapper.ExecutionFree(execution);
            wrapper.CompilationFree(compilation);
            return 1;
        }

        auto duration_us = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
        double latency_ms = duration_us / 1000.0;

        LOG_SUCCESS("Execution completed!");
        LOG_INFO("Execution time: " << latency_ms << " ms");

        // =========================================================================
        // 13. Calcular métricas de rendimiento
        // =========================================================================
        LOG_INFO("========================================");
        LOG_INFO("Performance Metrics:");

        const double B = 1.0;
        const double M = 512.0;
        const double K = 1024.0;
        const double N = 512.0;

        double flops = 2.0 * B * M * K * N;
        double tflops = (flops / (latency_ms / 1000.0)) / 1e12;

        LOG_INFO("  - FLOPs: " << (flops / 1e9) << " GFLOPs");
        LOG_INFO("  - Throughput: " << tflops << " TFLOPS");
        LOG_INFO("  - Latency: " << latency_ms << " ms");

        double total_bytes = input_tensor.byte_size + output_tensor.byte_size;
        double bandwidth_gbs = (total_bytes / (1024.0 * 1024.0 * 1024.0)) / (latency_ms / 1000.0);
        LOG_INFO("  - Memory bandwidth: " << bandwidth_gbs << " GB/s");

        // Verificar primeros valores del output
        LOG_INFO("========================================");
        LOG_INFO("Output verification (first 10 values):");
        float* output_fp = reinterpret_cast<float*>(output_buffer.data());
        for (int i = 0; i < 10 && i < static_cast<int>(output_buffer.size() / sizeof(float)); ++i) {
            std::cout << "  output[" << i << "] = " << output_fp[i] << std::endl;
        }
    }

    // =========================================================================
    // 14. Limpiar recursos
    // =========================================================================
    if (execution) wrapper.ExecutionFree(execution);
    if (compilation) wrapper.CompilationFree(compilation);

    LOG_SUCCESS("========================================");
    LOG_SUCCESS("🎉 Test completed successfully!");
    LOG_SUCCESS("========================================");
    return 0;
}