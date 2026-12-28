// =============================================================================
// Arquivo:      ponte.hpp (NUCLEO/ponte.hpp)
// Camada:       Contrato de Entrada/Saída (100% Agnóstico de Hardware)
// Responsável:  Define a classe base Ponte, o catálogo de motores (TipoMotor)
//               e os utilitários compartilhados de leitura e conversão de texto.
// Dependências: NUCLEO/topog.hpp e STL C++20
// =============================================================================
#pragma once
#include "NUCLEO/topog.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace TP
{
// 1. Catálogo de Motores (Protocolos Suportados)
enum class TipoMotor
{
    LeicaDxf = 0,
    GeodeticGD5 = 1
    // Futuros motores: TopconGts, Ruide, Nikon...
};

// 2. Classe Base Abstrata (Padrão Template Method + Factory Method)
class Ponte
{
protected:
    static std::string_view Trim(std::string_view s) noexcept;
    static double ParaDouble(std::string_view s) noexcept;
    static int ParaInt(std::string_view s) noexcept;

public:
    virtual ~Ponte() = default;

    // Carrega um arquivo binário inteiro para a RAM de uma só vez
    static std::vector<char> CarregaBuf(const std::filesystem::path& caminho);

    // Fábrica (Factory): Instancia o motor correspondente ao TipoMotor escolhido
    static std::unique_ptr<Ponte> CriarMotor(TipoMotor tipo);

    // Contrato obrigatório que cada fabricante implementa
    virtual bool TraduzBuffer(std::vector<char>& buffer, Topografia& destino) = 0;

    // Métodos de fachada para arquivos (orquestram leitura de disco + tradução)
    bool ImportaArquivo(const std::filesystem::path& caminho, Topografia& destino);
    static bool ImportaCsv(const std::filesystem::path& caminho, Topografia& destino);

    // Exportação para formato nativo da estação
    virtual std::string GerarBufferEnvio(const Topografia&) const { return {}; }
};
} // namespace TP
