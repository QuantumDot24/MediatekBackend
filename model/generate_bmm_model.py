# generate_small_bmm_model.py
# Modelo más pequeño para probar el pipeline completo
import torch

class BatchMatMulModel(torch.nn.Module):
    def __init__(self, M=512, K=1024, N=512):
        super().__init__()
        # Peso constante más pequeño
        self.register_buffer("weight", torch.randn(1, K, N, dtype=torch.float32))

    def forward(self, x):
        # x: [1, M, K]
        # weight: [1, K, N]
        # output: [1, M, N]
        return torch.bmm(x, self.weight)

# Dimensiones reducidas (1/16 del modelo original)
M, K, N = 512, 1024, 512

model = BatchMatMulModel(M, K, N)
dummy_input = torch.randn(1, M, K)

# Verifica que funcione
output = model(dummy_input)
print(f"Output shape: {output.shape}")  # [1, 512, 512]
print(f"Weight size: {model.weight.numel() * 4 / (1024**2):.2f} MB")  # ~2 MB
print(f"Input size: {M * K * 4 / (1024**2):.2f} MB")  # ~2 MB
print(f"Output size: {M * N * 4 / (1024**2):.2f} MB")  # ~1 MB
print(f"Total: ~5 MB (vs 144 MB original)")

# Guarda el modelo
torch.save(model.state_dict(), "bmm_model.pth")
print("\nSaved bmm_model.pth")