// =============================================================================
// Arquivo:      gd5_coleta.hpp (C:\DEV\Coletor\PROTOCOLO\gd5_coleta.hpp)
// Camada:       Protocolo em Tempo Real (Geodetic GD5 / South NTS)
// Dependências: observacao_gd5.hpp e STL C++20.
// =============================================================================
#pragma once
#include "PROTOCOLO/observacao_gd5.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace TP
{
class Gd5Coleta
{
public:
    static unsigned char CalcularBcc(std::string_view corpo) noexcept;
    static std::string MontarQuadro(std::string_view corpo);
    static std::string QuadroAck();

    // Decodifica os 45 bytes a partir de '?' (?+sd m zen+az d+hd [t|*]temp const ppm).
    // Usado tanto pela sessão em tempo real quanto pelo parser de arquivo .raw (geodetic.cpp).
    static bool DecodificarBloco45(std::string_view bloco45, ObservacaoGd5& out) noexcept;

    // Aceita a linha crua terminada em ETX/CR/LF (valida BCC e preenche ObservacaoGd5).
    static std::optional<ObservacaoGd5> DecodificarLinha(std::string_view linhaBruta) noexcept;
};
} // namespace TP
