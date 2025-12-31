// NeuronWrapper.cpp - COMPLETO y corregido
#include "NeuronWrapper.h"
#include <dlfcn.h>
#include <cstring>
#include <iostream>
#include <cerrno>

// Logging personalizado para NeuronWrapper
#undef LOG_INFO
#undef LOG_ERROR
#undef LOG_SUCCESS
#define LOG_INFO(msg)    std::cout << "[NeuronWrapper][INFO] " << msg << "\n"
#define LOG_ERROR(msg)   std::cerr << "[NeuronWrapper][ERROR] " << msg << "\n"
#define LOG_SUCCESS(msg) std::cout << "[NeuronWrapper][✅] " << msg << "\n"

NeuronWrapper::NeuronWrapper() = default;

NeuronWrapper::~NeuronWrapper() {
    if (lib_handle_) {
        dlclose(lib_handle_);
        lib_handle_ = nullptr;
    }
}

bool NeuronWrapper::Load() {
    const char* libs[] = {
        "libneuronusdk_adapter.mtk.so",
        "libneuronusdk_adapter.9.mtk.so",
        "libneuron_adapter_mgvi.so"
    };

    for (const char* lib : libs) {
        lib_handle_ = dlopen(lib, RTLD_LAZY);
        if (lib_handle_) {
            break;
        }
    }

    if (!lib_handle_) {
        LOG_ERROR("Failed to load any Neuron adapter library.");
        return false;
    }

#define LOAD_SYM(func) \
    do { \
        func = reinterpret_cast<decltype(func)>(dlsym(lib_handle_, #func)); \
        if (!func) { \
            LOG_ERROR("Failed to load symbol: " #func); \
            dlclose(lib_handle_); \
            lib_handle_ = nullptr; \
            return false; \
        } \
    } while (0)

    // Model API
    LOAD_SYM(NeuronModel_create);
    LOAD_SYM(NeuronModel_free);
    LOAD_SYM(NeuronModel_addOperand);
    LOAD_SYM(NeuronModel_setOperandValue);
    LOAD_SYM(NeuronModel_addOperation);
    LOAD_SYM(NeuronModel_identifyInputsAndOutputs);
    LOAD_SYM(NeuronModel_finish);
    LOAD_SYM(NeuronModel_getExtensionOperandType);
    LOAD_SYM(NeuronModel_getExtensionOperationType);

    // Compilation API
    LOAD_SYM(NeuronCompilation_create);
    LOAD_SYM(NeuronCompilation_free);
    LOAD_SYM(NeuronCompilation_setPreference);
    LOAD_SYM(NeuronCompilation_getSupportedOperations);
    LOAD_SYM(NeuronCompilation_finish);

    // Execution API
    LOAD_SYM(NeuronExecution_create);
    LOAD_SYM(NeuronExecution_free);
    LOAD_SYM(NeuronExecution_setInputFromMemory);
    LOAD_SYM(NeuronExecution_setOutputFromMemory);
    LOAD_SYM(NeuronExecution_compute);

#undef LOAD_SYM

    return true;
}

// === Model API ===
NeuronModel* NeuronWrapper::ModelCreate() {
    if (!NeuronModel_create) return nullptr;
    NeuronModel* model = nullptr;
    int ret = NeuronModel_create(&model);
    return (ret == NEURON_NO_ERROR) ? model : nullptr;
}

void NeuronWrapper::ModelFree(NeuronModel* m) {
    if (m && NeuronModel_free) {
        NeuronModel_free(m);
    }
}

int NeuronWrapper::ModelAddOperand(NeuronModel* m, const NeuronOperandType* t) {
    return NeuronModel_addOperand ? NeuronModel_addOperand(m, t) : NEURON_UNEXPECTED_NULL;
}

int NeuronWrapper::ModelSetOperandValue(NeuronModel* m, int32_t i, const void* d, size_t l) {
    return NeuronModel_setOperandValue ? NeuronModel_setOperandValue(m, i, d, l) : NEURON_UNEXPECTED_NULL;
}

int NeuronWrapper::ModelAddOperation(NeuronModel* m, NeuronOperationType t,
                                     uint32_t ic, const int32_t* in,
                                     uint32_t oc, const int32_t* out) {
    return NeuronModel_addOperation ? NeuronModel_addOperation(m, t, ic, in, oc, out) : NEURON_UNEXPECTED_NULL;
}

int NeuronWrapper::ModelIdentifyInputsAndOutputs(NeuronModel* m,
                                                 uint32_t ic, const int32_t* in,
                                                 uint32_t oc, const int32_t* out) {
    return NeuronModel_identifyInputsAndOutputs
        ? NeuronModel_identifyInputsAndOutputs(m, ic, in, oc, out)
        : NEURON_UNEXPECTED_NULL;
}

int NeuronWrapper::ModelFinish(NeuronModel* m) {
    return NeuronModel_finish ? NeuronModel_finish(m) : NEURON_UNEXPECTED_NULL;
}

int NeuronWrapper::ModelGetExtensionOperandType(NeuronModel* m, const char* name,
                                                uint32_t ver, int32_t* type) {
    return NeuronModel_getExtensionOperandType
        ? NeuronModel_getExtensionOperandType(m, name, ver, type)
        : NEURON_UNEXPECTED_NULL;
}

int NeuronWrapper::ModelGetExtensionOperationType(NeuronModel* m, const char* name,
                                                  const char* ver, int32_t* type) {
    return NeuronModel_getExtensionOperationType
        ? NeuronModel_getExtensionOperationType(m, name, ver, type)
        : NEURON_UNEXPECTED_NULL;
}

// === Compilation API ===
NeuronCompilation* NeuronWrapper::CompilationCreate(NeuronModel* model) {
    if (!NeuronCompilation_create) return nullptr;
    NeuronCompilation* comp = nullptr;
    int ret = NeuronCompilation_create(model, &comp);
    return (ret == NEURON_NO_ERROR) ? comp : nullptr;
}

void NeuronWrapper::CompilationFree(NeuronCompilation* c) {
    if (c && NeuronCompilation_free) {
        NeuronCompilation_free(c);
    }
}

int NeuronWrapper::CompilationSetPreference(NeuronCompilation* c, int32_t preference) {
    return NeuronCompilation_setPreference
        ? NeuronCompilation_setPreference(c, preference)
        : NEURON_UNEXPECTED_NULL;
}

int NeuronWrapper::CompilationGetSupportedOperations(NeuronCompilation* c,
                                                     uint32_t opCount,
                                                     bool* supported) {
    return NeuronCompilation_getSupportedOperations
        ? NeuronCompilation_getSupportedOperations(c, opCount, supported)
        : NEURON_UNEXPECTED_NULL;
}

int NeuronWrapper::CompilationFinish(NeuronCompilation* c) {
    return NeuronCompilation_finish ? NeuronCompilation_finish(c) : NEURON_UNEXPECTED_NULL;
}

// === Execution API ===
NeuronExecution* NeuronWrapper::ExecutionCreate(NeuronCompilation* comp) {
    if (!NeuronExecution_create) return nullptr;
    NeuronExecution* exec = nullptr;
    int ret = NeuronExecution_create(comp, &exec);
    return (ret == NEURON_NO_ERROR) ? exec : nullptr;
}

void NeuronWrapper::ExecutionFree(NeuronExecution* e) {
    if (e && NeuronExecution_free) {
        NeuronExecution_free(e);
    }
}

int NeuronWrapper::ExecutionSetInputFromMemory(NeuronExecution* e, int32_t i,
                                               const NeuronMemory* mem,
                                               size_t off, size_t len) {
    // Nota: La firma real espera un `const NeuronOperandType*` como tercer parámetro.
    // En la práctica, se pasa nullptr.
    return NeuronExecution_setInputFromMemory
        ? NeuronExecution_setInputFromMemory(e, static_cast<uint32_t>(i), mem, off, len)
        : NEURON_UNEXPECTED_NULL;
}

int NeuronWrapper::ExecutionSetOutputFromMemory(NeuronExecution* e, int32_t i,
                                                const NeuronMemory* mem,
                                                size_t off, size_t len) {
    return NeuronExecution_setOutputFromMemory
        ? NeuronExecution_setOutputFromMemory(e, static_cast<uint32_t>(i), mem, off, len)
        : NEURON_UNEXPECTED_NULL;
}

int NeuronWrapper::ExecutionCompute(NeuronExecution* e) {
    return NeuronExecution_compute ? NeuronExecution_compute(e) : NEURON_UNEXPECTED_NULL;
}