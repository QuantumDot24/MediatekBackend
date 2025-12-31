// YetParser.cpp - Versión corregida con soporte para flags I/O
#include "YetParser.h"
#include <cstdio>
#include <iostream>
#include <unordered_map>
#include <cstring>

std::string YetParser::ReadString(FILE* f) {
    uint32_t len = ReadU32(f);
    if (len == 0) return "";

    std::string s(len, '\0');
    if (fread(&s[0], 1, len, f) != len) {
        std::cerr << "[YetParser][ERROR] Failed to read string of length " << len << std::endl;
        return "";
    }
    return s;
}

uint32_t YetParser::ReadU32(FILE* f) {
    uint32_t val;
    if (fread(&val, sizeof(val), 1, f) != 1) {
        std::cerr << "[YetParser][ERROR] Failed to read uint32" << std::endl;
        return 0;
    }
    return val;
}

uint64_t YetParser::ReadU64(FILE* f) {
    uint64_t val;
    if (fread(&val, sizeof(val), 1, f) != 1) {
        std::cerr << "[YetParser][ERROR] Failed to read uint64" << std::endl;
        return 0;
    }
    return val;
}

uint8_t YetParser::ReadU8(FILE* f) {
    uint8_t val;
    if (fread(&val, sizeof(val), 1, f) != 1) {
        std::cerr << "[YetParser][ERROR] Failed to read uint8" << std::endl;
        return 0;
    }
    return val;
}

bool YetParser::Parse(const std::string& filepath, YetModel& yet_model) {
    FILE* f = fopen(filepath.c_str(), "rb");
    if (!f) {
        std::cerr << "[YetParser][ERROR] Failed to open " << filepath << std::endl;
        return false;
    }

    std::cout << "[YetParser][INFO] Parsing " << filepath << std::endl;

    // ========== HEADER ==========
    char magic[4];
    if (fread(magic, 4, 1, f) != 1 || memcmp(magic, "YET1", 4) != 0) {
        std::cerr << "[YetParser][ERROR] Invalid magic number (expected 'YET1')" << std::endl;
        fclose(f);
        return false;
    }

    uint32_t version = ReadU32(f);
    std::cout << "[YetParser][INFO] Format version: " << version << std::endl;

    if (version != 2) {
        std::cerr << "[YetParser][ERROR] Unsupported version: " << version
                  << " (expected 2). Regenerate .yet file with updated pth_to_yet.py" << std::endl;
        fclose(f);
        return false;
    }

    uint32_t op_count = ReadU32(f);
    uint32_t tensor_count = ReadU32(f);

    std::cout << "[YetParser][INFO] Tensors: " << tensor_count
              << ", Operations: " << op_count << std::endl;

    // ========== TENSORES ==========
    yet_model.tensors.resize(tensor_count);
    std::unordered_map<std::string, int32_t> name_to_index;

    for (uint32_t i = 0; i < tensor_count; ++i) {
        auto& tensor = yet_model.tensors[i];

        // Leer nombre
        std::string name = ReadString(f);
        if (name.empty()) {
            std::cerr << "[YetParser][ERROR] Empty tensor name at index " << i << std::endl;
            fclose(f);
            return false;
        }
        name_to_index[name] = static_cast<int32_t>(i);

        // Leer dtype
        uint32_t dtype = ReadU32(f);
        if (dtype == 0) {
            tensor.dtype = YetTensor::FLOAT32;
        } else {
            std::cerr << "[YetParser][ERROR] Unsupported dtype: " << dtype
                      << " for tensor " << name << std::endl;
            fclose(f);
            return false;
        }

        // Leer dimensiones
        uint32_t dim_count = ReadU32(f);
        tensor.shape.resize(dim_count);
        for (uint32_t d = 0; d < dim_count; ++d) {
            tensor.shape[d] = ReadU32(f);
        }

        // ========== NUEVO: Leer flags is_input / is_output ==========
        uint8_t is_input = ReadU8(f);
        uint8_t is_output = ReadU8(f);

        // Guardar en índices globales
        if (is_input) {
            yet_model.input_indices.push_back(static_cast<int32_t>(i));
            std::cout << "[YetParser][INFO]   Tensor[" << i << "] '" << name
                      << "' marked as INPUT" << std::endl;
        }
        if (is_output) {
            yet_model.output_indices.push_back(static_cast<int32_t>(i));
            std::cout << "[YetParser][INFO]   Tensor[" << i << "] '" << name
                      << "' marked as OUTPUT" << std::endl;
        }

        // Leer has_data flag
        uint8_t has_data = ReadU8(f);

        if (has_data) {
            // Tensor con datos (peso constante)
            uint64_t data_size = ReadU64(f);
            tensor.byte_size = static_cast<size_t>(data_size);

            std::cout << "[YetParser][INFO]   Tensor[" << i << "] '" << name << "' shape=[";
            for (size_t d = 0; d < tensor.shape.size(); ++d) {
                if (d > 0) std::cout << "x";
                std::cout << tensor.shape[d];
            }
            std::cout << "] data=" << tensor.byte_size << " bytes" << std::endl;

            if (tensor.byte_size == 0) {
                std::cerr << "[YetParser][WARNING] Tensor " << name << " has has_data=true but size=0" << std::endl;
                tensor.data = nullptr;
            } else {
                // Alinear a 64 bytes para NPU MediaTek (MDLA)
                const size_t alignment = 64;
                void* aligned_ptr = nullptr;

                if (posix_memalign(&aligned_ptr, alignment, tensor.byte_size) != 0) {
                    std::cerr << "[YetParser][ERROR] Failed to allocate "
                              << tensor.byte_size << " bytes for tensor " << name << std::endl;
                    fclose(f);
                    return false;
                }

                if (fread(aligned_ptr, 1, tensor.byte_size, f) != tensor.byte_size) {
                    std::cerr << "[YetParser][ERROR] Failed to read tensor data for " << name << std::endl;
                    free(aligned_ptr);
                    fclose(f);
                    return false;
                }

                tensor.data = aligned_ptr;
            }
        } else {
            // Tensor sin datos (input/output en runtime)
            uint64_t expected_size = ReadU64(f);
            tensor.byte_size = static_cast<size_t>(expected_size);
            tensor.data = nullptr;

            std::cout << "[YetParser][INFO]   Tensor[" << i << "] '" << name << "' shape=[";
            for (size_t d = 0; d < tensor.shape.size(); ++d) {
                if (d > 0) std::cout << "x";
                std::cout << tensor.shape[d];
            }
            std::cout << "] (runtime buffer, expected " << tensor.byte_size << " bytes)" << std::endl;
        }
    }

    // ========== OPERACIONES ==========
    yet_model.ops.reserve(op_count);

    std::cout << "[YetParser][INFO] Parsing operations..." << std::endl;

    for (uint32_t i = 0; i < op_count; ++i) {
        YetOp op;
        std::string op_name = ReadString(f);

        std::cout << "[YetParser][INFO]   Op[" << i << "] type='" << op_name << "'";

        if (op_name == "BatchMatMul") {
            op.op_type = YetOp::BATCH_MATMUL;
        } else if (op_name == "RMSNorm") {
            op.op_type = YetOp::RMS_NORM;
        } else {
            std::cerr << "\n[YetParser][ERROR] Unknown operation: " << op_name << std::endl;
            fclose(f);
            return false;
        }

        // Leer inputs
        uint32_t input_count = ReadU32(f);
        op.input_indices.resize(input_count);
        std::cout << " inputs=[";
        for (uint32_t j = 0; j < input_count; ++j) {
            std::string input_name = ReadString(f);
            if (name_to_index.count(input_name) == 0) {
                std::cerr << "\n[YetParser][ERROR] Unknown input tensor: " << input_name << std::endl;
                fclose(f);
                return false;
            }
            op.input_indices[j] = name_to_index[input_name];
            if (j > 0) std::cout << ",";
            std::cout << input_name << ":" << op.input_indices[j];
        }
        std::cout << "]";

        // Leer outputs
        uint32_t output_count = ReadU32(f);
        op.output_indices.resize(output_count);
        std::cout << " outputs=[";
        for (uint32_t j = 0; j < output_count; ++j) {
            std::string output_name = ReadString(f);
            if (name_to_index.count(output_name) == 0) {
                std::cerr << "\n[YetParser][ERROR] Unknown output tensor: " << output_name << std::endl;
                fclose(f);
                return false;
            }
            op.output_indices[j] = name_to_index[output_name];
            if (j > 0) std::cout << ",";
            std::cout << output_name << ":" << op.output_indices[j];
        }
        std::cout << "]" << std::endl;

        yet_model.ops.push_back(op);
    }

    fclose(f);

    // ========== VALIDACIÓN FINAL ==========
    std::cout << "[YetParser][INFO] Model summary:" << std::endl;
    std::cout << "  - Total tensors: " << yet_model.tensors.size() << std::endl;
    std::cout << "  - Model inputs: " << yet_model.input_indices.size() << " (indices: ";
    for (size_t i = 0; i < yet_model.input_indices.size(); ++i) {
        if (i > 0) std::cout << ", ";
        std::cout << yet_model.input_indices[i];
    }
    std::cout << ")" << std::endl;

    std::cout << "  - Model outputs: " << yet_model.output_indices.size() << " (indices: ";
    for (size_t i = 0; i < yet_model.output_indices.size(); ++i) {
        if (i > 0) std::cout << ", ";
        std::cout << yet_model.output_indices[i];
    }
    std::cout << ")" << std::endl;

    std::cout << "  - Operations: " << yet_model.ops.size() << std::endl;

    if (yet_model.input_indices.empty()) {
        std::cerr << "[YetParser][ERROR] No input tensors found! Check .yet file." << std::endl;
        return false;
    }

    if (yet_model.output_indices.empty()) {
        std::cerr << "[YetParser][ERROR] No output tensors found! Check .yet file." << std::endl;
        return false;
    }

    std::cout << "[YetParser][SUCCESS] ✅ Parsing completed" << std::endl;
    return true;
}