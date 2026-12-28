// =============================================================================
// Arquivo:      gd5_coleta.hpp (C:\DEV\Coletor\PROTOCOLO\gd5_coleta.hpp)
// Camada:       Protocolo em Tempo Real (Geodetic GD5 / South NTS)
// Dependências: Apenas STL C++20.
// =============================================================================
#pragma once
#include <optional>
#include <string>
#include <string_view>

namespace TP
{
struct ObservacaoGd5
{
    double sdMetros = 0.0;   // Distância inclinada (m)
    double hdMetros = 0.0;   // Distância horizontal (m)
    double vGraus = 0.0;     // Ângulo zenital/vertical em graus decimais
    double hzGraus = 0.0;    // Ângulo horizontal em graus decimais
    int tempCelsius = 0;     // Temperatura (°C)
    int constanteMm = 0;     // Constante de prisma (mm)
    int ppm = 0;             // Correção atmosférica (ppm)
};

class Gd5Coleta
{
public:
    static unsigned char CalcularBcc(std::string_view corpo) noexcept;
    static std::string MontarQuadro(std::string_view corpo);
    static std::string QuadroAck();

    // Aceita a linha crua terminada em ETX/CR/LF (com ou sem CR/LF no fim).
    static std::optional<ObservacaoGd5> DecodificarLinha(std::string_view linhaBruta) noexcept;
};
} // namespace TP
