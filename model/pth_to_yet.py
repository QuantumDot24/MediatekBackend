# pth_to_yet_small.py - Convierte el modelo pequeño
import torch
import struct

def write_str(f, s):
    f.write(struct.pack("I", len(s)))
    f.write(s.encode())

def write_tensor(f, name, tensor, is_input=False, is_output=False, has_data=True):
    write_str(f, name)
    f.write(struct.pack("I", 0))  # FP32

    dims = list(tensor.shape)
    f.write(struct.pack("I", len(dims)))
    for d in dims:
        f.write(struct.pack("I", d))

    f.write(struct.pack("B", 1 if is_input else 0))
    f.write(struct.pack("B", 1 if is_output else 0))
    f.write(struct.pack("B", 1 if has_data else 0))

    if has_data:
        data = tensor.detach().cpu().numpy().astype("float32").tobytes()
        f.write(struct.pack("Q", len(data)))
        f.write(data)
    else:
        expected_size = tensor.numel() * 4
        f.write(struct.pack("Q", expected_size))

print("=== Small YET Converter ===")

# Cargar modelo pequeño
state_dict = torch.load("bmm_model.pth", map_location="cpu")
weight = state_dict["weight"]

print(f"Weight shape: {weight.shape}")

# Dimensiones: [1, K, N]
batch, K, N = weight.shape
M = 512  # Del generate_small_bmm_model.py

print(f"Dimensions: M={M}, K={K}, N={N}")
print(f"Total memory: ~{(M*K + K*N + M*N)*4 / (1024**2):.2f} MB")

with open("bmm_model.yet", "wb") as f:
    # Header
    f.write(b"YET1")
    f.write(struct.pack("I", 2))  # Version 2
    f.write(struct.pack("I", 1))  # 1 operation
    f.write(struct.pack("I", 3))  # 3 tensors

    # Tensors
    print("\n--- Writing tensors ---")

    # Input
    print(f"  [0] input: [1, {M}, {K}]")
    input_shape = torch.zeros(1, M, K)
    write_tensor(f, "input", input_shape, is_input=True, has_data=False)

    # Weight
    print(f"  [1] weight: {list(weight.shape)} ({weight.numel() * 4 / (1024**2):.2f} MB)")
    write_tensor(f, "weight", weight, has_data=True)

    # Output
    print(f"  [2] output: [1, {M}, {N}]")
    output_shape = torch.zeros(1, M, N)
    write_tensor(f, "output", output_shape, is_output=True, has_data=False)

    # Operation
    print("\n--- Writing operation ---")
    print("  [0] BatchMatMul(input, weight) -> output")
    write_str(f, "BatchMatMul")
    f.write(struct.pack("I", 2))
    write_str(f, "input")
    write_str(f, "weight")
    f.write(struct.pack("I", 1))
    write_str(f, "output")

print("\n✅ Saved bmm_model.yet")

import os
file_size = os.path.getsize("bmm_model.yet")
print(f"File size: {file_size / (1024**2):.2f} MB")