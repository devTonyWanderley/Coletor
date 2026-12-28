// =============================================================================
// Arquivo:      observacao_gd5.hpp (PROTOCOLO/observacao_gd5.hpp)
// Camada:       Protocolo Compartilhado (top, Serial e Coletor)
// Responsável:  Representação única de uma observação/registro da Geodetic GD5
// Dependências: Apenas STL C++20.
// =============================================================================
#pragma once
#include <string_view>

namespace TP
{
enum class TipoRegistroGd5
{
    Desconhecido,
    Estacao,
    VisadaPonto,
    VisadaDirecao
};

struct ObservacaoGd5
{
    // 1. Metadados de Caderneta (preenchidos pelo parser .raw ou pela tela do Coletor)
    TipoRegistroGd5 tipo = TipoRegistroGd5::Desconhecido;
    std::string_view nome;
    std::string_view atri;
    double altSinal = 0.0;     // Altura do instrumento (hi) ou do prisma (hs) em metros

    // 2. Observações Polares
    double sdMetros = 0.0;     // Distância inclinada (m)
    double hdMetros = 0.0;     // Distância horizontal (m)
    double zenitalGraus = 0.0; // Ângulo zenital/vertical em graus decimais
    double azimuteGraus = 0.0; // Ângulo horizontal / Azimute em graus decimais

    // 3. Telemetria do Sensor
    int tempCelsius = 0;       // Temperatura (°C)
    int constanteMm = 0;       // Constante de prisma (mm)
    int ppm = 0;               // Correção atmosférica (ppm)
};
} // namespace TP
