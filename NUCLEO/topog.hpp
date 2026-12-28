// =============================================================================
// Arquivo:      topog.hpp (C:DEV\Serial\NUCLEO\topog.hpp)
// Camada:       Núcleo
// Responsável:  Define as entidades fundamentais da topografia (IdPnt, Ponto,
//               SemiReta) e o contêiner principal do levantamento (Topografia).
// Dependências: STL C++20
// =============================================================================
#pragma once
//#include <numbers>
#include <limits>
#include <vector>
#include <string>

namespace TP
{
//--Macros e constantes--
inline constexpr double PI = 3.14159265358979323846;
// 1. Utilitário Matemático em Tempo de Compilação (constexpr)
// Converte graus decimais para radianos sem custo em tempo de execução.
constexpr double GrausPraRad(double g) noexcept { return (g * PI) / 180.0; }

//--Structs--
// 2. Identidade Base (Gerenciamento Manual de Memória - Regra dos Cinco)
// Guarda Nome (ID) e Atributo (COD) usando ponteiros brutos (char*) para manter
// as estruturas leves, sem o peso de dois std::string por ponto em nuvens grandes.
struct IdPnt
{
    char* Nome = nullptr;
    char* Atri = nullptr;
    IdPnt() = default;
    IdPnt(const char* id, const char* atr);
    IdPnt(const IdPnt& outro);
    IdPnt(IdPnt&& outro) noexcept;
    IdPnt& operator=(const IdPnt& outro);
    IdPnt& operator=(IdPnt&& outro) noexcept;
    ~IdPnt();
};

// 3. Ponto Topográfico 3D
// Herda Nome e Atri de IdPnt e inicia coordenadas como NaN (Not-a-Number) para
// distinguir claramente "coordenada ou cota não medida" de "coordenada ou cota
// igual a zero".
struct Ponto : public IdPnt
{
    double Abci = std::numeric_limits<double>::quiet_NaN();
    double Orde = std::numeric_limits<double>::quiet_NaN();
    double Cota = std::numeric_limits<double>::quiet_NaN();
    Ponto() = default;
    Ponto(const char* id, const char* atr, double x, double y, double z);
};

// 4. Semirreta (Visadas apenas angulares sem distância medida)
struct SemiReta : public IdPnt
{
    Ponto P0;
    Ponto P1;
    SemiReta() = default;
    SemiReta(const char* id, const char* atr, const Ponto& origem, const Ponto& diretorUnitario);
    SemiReta(const char* id, const char* atr, double x0, double y0, double z0, double x1, double y1, double z1);
};

//--Classes--
// 5. Contêiner Central do Levantamento
// É o objeto preenchido pelas Pontes (Leica/GD5) e lido pela Saída (ExportaDxf).
class Topografia
{
public:
    std::vector<Ponto> Pontos;
    std::vector<SemiReta> SemiRetas;
    Topografia() = default;

    // Varre Pontos e devolve a lista ordenada e sem repetição dos códigos (COD)
    // usados no levantamento, alimentando a triagem na janela gráfica.
    std::vector<std::string> ListaCodigos() const;
    // Translada todo o levantamento (Pontos e SemiRetas) para que o ponto no
    // índice 'indicePivo' passe a ter exatamente as coordenadas (novoX, novoY, novoZ).
    // Se alguma nova coordenada for NaN, aquele eixo não sofre translação.
    void TransladarPorPonto(size_t indicePivo, double novoX, double novoY, double novoZ);
};
} // namespace TP
