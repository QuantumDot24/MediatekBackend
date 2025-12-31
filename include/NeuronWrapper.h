// NeuronWrapper.h
#ifndef YADRA_MTK_NEURON_WRAPPER_H
#define YADRA_MTK_NEURON_WRAPPER_H

#include <cstdint>
#include <cstddef>
#include <dlfcn.h>
#include "NeuronAdapter.h"

class NeuronWrapper {
public:
    NeuronWrapper();
    ~NeuronWrapper();

    bool Load();

    // --- Model API ---
    NeuronModel* ModelCreate();
    void ModelFree(NeuronModel* model);
    int ModelAddOperand(NeuronModel* model, const NeuronOperandType* type);
    int ModelSetOperandValue(NeuronModel* model, int32_t index, const void* data, size_t length);
    int ModelAddOperation(NeuronModel* model, NeuronOperationType type,
                          uint32_t inputCount, const int32_t* inputs,
                          uint32_t outputCount, const int32_t* outputs);
    int ModelIdentifyInputsAndOutputs(NeuronModel* model,
                                      uint32_t inputCount, const int32_t* inputs,
                                      uint32_t outputCount, const int32_t* outputs);
    int ModelFinish(NeuronModel* model);
    int ModelGetExtensionOperandType(NeuronModel* model, const char* name, uint32_t version, int32_t* type);
    int ModelGetExtensionOperationType(NeuronModel* m, const char* name, const char* ver, int32_t* type);
    // int ModelGetExtensionOperationType(NeuronModel* model, const char* name, uint32_t version, int32_t* type);
    // En class NeuronWrapper
    // ✅ Correcto (opción 1: sin calificador)
    int ModelGetExtensionOperationType(
        NeuronModel* model,
        const char* extension_prefix,
        const char* operation_name,
        int32_t* operation_type
    ) const {
        if (NeuronModel_getExtensionOperationType) {
            return NeuronModel_getExtensionOperationType(
                model,
                extension_prefix,
                operation_name,
                operation_type
            );
        }
        return NEURON_BAD_STATE;
    }
    // --- Compilation API ---
    NeuronCompilation* CompilationCreate(NeuronModel* model);
    void CompilationFree(NeuronCompilation* compilation);
    int CompilationSetPreference(NeuronCompilation* compilation, int32_t preference);
    int CompilationGetSupportedOperations(NeuronCompilation* compilation, uint32_t opCount, bool* supported);
    int CompilationFinish(NeuronCompilation* compilation);

    // --- Execution API ---
    NeuronExecution* ExecutionCreate(NeuronCompilation* compilation);
    void ExecutionFree(NeuronExecution* execution);
    int ExecutionSetInputFromMemory(NeuronExecution* exec, int32_t index,
                                    const NeuronMemory* memory, size_t offset, size_t length);
    int ExecutionSetOutputFromMemory(NeuronExecution* exec, int32_t index,
                                     const NeuronMemory* memory, size_t offset, size_t length);
    int ExecutionCompute(NeuronExecution* exec);

private:
    void* lib_handle_ = nullptr;

    // Model
    int (*NeuronModel_create)(NeuronModel**) = nullptr;
    void (*NeuronModel_free)(NeuronModel*) = nullptr;
    int (*NeuronModel_addOperand)(NeuronModel*, const NeuronOperandType*) = nullptr;
    int (*NeuronModel_setOperandValue)(NeuronModel*, int32_t, const void*, size_t) = nullptr;
    int (*NeuronModel_addOperation)(NeuronModel*, NeuronOperationType, uint32_t, const int32_t*, uint32_t, const int32_t*) = nullptr;
    int (*NeuronModel_identifyInputsAndOutputs)(NeuronModel*, uint32_t, const int32_t*, uint32_t, const int32_t*) = nullptr;
    int (*NeuronModel_finish)(NeuronModel*) = nullptr;
    int (*NeuronModel_getExtensionOperandType)(NeuronModel*, const char*, uint32_t, int32_t*) = nullptr;
    int (*NeuronModel_getExtensionOperationType)(NeuronModel*, const char*, const char*, int32_t*) = nullptr;
    // Compilation
    int (*NeuronCompilation_create)(NeuronModel*, NeuronCompilation**) = nullptr;
    void (*NeuronCompilation_free)(NeuronCompilation*) = nullptr;
    int (*NeuronCompilation_setPreference)(NeuronCompilation*, int32_t) = nullptr;
    int (*NeuronCompilation_getSupportedOperations)(NeuronCompilation*, uint32_t, bool*) = nullptr; // ✅
    int (*NeuronCompilation_finish)(NeuronCompilation*) = nullptr;

    // Execution
    int (*NeuronExecution_create)(NeuronCompilation*, NeuronExecution**) = nullptr;
    void (*NeuronExecution_free)(NeuronExecution*) = nullptr;
    int (*NeuronExecution_setInputFromMemory)(NeuronExecution*, int32_t, const NeuronMemory*, size_t, size_t) = nullptr;
    int (*NeuronExecution_setOutputFromMemory)(NeuronExecution*, int32_t, const NeuronMemory*, size_t, size_t) = nullptr;
    int (*NeuronExecution_compute)(NeuronExecution*) = nullptr;
};

#endif // YADRA_MTK_NEURON_WRAPPER_H