// =============================================================================
// Arquivo:      topog.cpp (C:DEV\Serial\NUCLEO\topog.cpp)
// Camada:       Núcleo
// Responsável:  Define as entidades fundamentais da topografia (IdPnt, Ponto,
//               SemiReta) e o contêiner principal do levantamento (Topografia).
// Dependências: topog.hpp e STL C++20
// =============================================================================
#include "topog.hpp"
#include <cstring>
#include <algorithm>
#include <cmath>

namespace TP
{
//--Structs--
//  --IdPnt--
IdPnt::IdPnt(const char* id, const char* atr)
{
    if (id)
    {
        size_t m = std::strlen(id) + 1;
        Nome = new char[m];
        std::memcpy(Nome, id, m);
    }
    if (atr)
    {
        size_t n = std::strlen(atr) + 1;
        Atri = new char[n];
        std::memcpy(Atri, atr, n);
    }
}

IdPnt::IdPnt(const IdPnt& outro): IdPnt(outro.Nome, outro.Atri){}

IdPnt::IdPnt(IdPnt&& outro) noexcept : Nome(outro.Nome), Atri(outro.Atri)
{
    outro.Nome = nullptr;
    outro.Atri = nullptr;
}

IdPnt& IdPnt::operator=(const IdPnt& outro)
{
    if(this == &outro) return *this;
    char* novoNome = nullptr;
    char* novoAtri = nullptr;
    if (outro.Nome){
        size_t m = std::strlen(outro.Nome) + 1;
        novoNome = new char[m];
        std::memcpy(novoNome, outro.Nome, m);
    }
    if (outro.Atri){
        size_t n = std::strlen(outro.Atri) + 1;
        novoAtri = new char[n];
        std::memcpy(novoAtri, outro.Atri, n);
    }
    delete[] Nome;
    delete[] Atri;
    Nome = novoNome;
    Atri = novoAtri;
    return *this;
}

IdPnt& IdPnt::operator=(IdPnt&& outro) noexcept
{
    if (this == &outro) return *this;
    delete[] Nome;
    delete[] Atri;
    Nome = outro.Nome;
    Atri = outro.Atri;
    outro.Nome = nullptr;
    outro.Atri = nullptr;
    return *this;
}

IdPnt::~IdPnt()
{
    delete[] Nome;
    delete[] Atri;
}

//  --Ponto--
Ponto::Ponto(const char *id, const char *atr, double x, double y, double z) : IdPnt(id, atr), Abci(x), Orde(y), Cota(z){}

//  --SemiReta--
SemiReta::SemiReta(const char* id, const char* atr, const Ponto& origem, const Ponto& diretorUnitario)
    : IdPnt(id, atr), P0(origem), P1(diretorUnitario) {}

SemiReta::SemiReta(const char* id, const char* atr, double x0, double y0, double z0, double x1, double y1, double z1)
    : IdPnt(id, atr), P0(nullptr, nullptr, x0, y0, z0), P1(nullptr, nullptr, x1, y1, z1) {}

//--Classes--
//  --Topografia--
std::vector<std::string> Topografia::ListaCodigos() const
{
    std::vector<std::string> codigos;
    bool temSemCodigo = false;
    for(const Ponto &pt : Pontos)
    {
        if(!pt.Atri || *pt.Atri == '\0')
        {
            temSemCodigo = true;
            continue;
        }
        std::string cod(pt.Atri);
        if(std::find(codigos.begin(), codigos.end(), cod) == codigos.end()) codigos.push_back(std::move(cod));
    }
    std::sort(codigos.begin(), codigos.end());
    if(temSemCodigo) codigos.push_back("(Sem Codigo)");
    return codigos;
}

void Topografia::TransladarPorPonto(size_t indicePivo, double novoX, double novoY, double novoZ)
{
    if (indicePivo >= Pontos.size()) return;

    const Ponto& pivo = Pontos[indicePivo];

    // Calcula os deltas apenas se tanto o ponto original quanto o valor alvo forem válidos (não-NaN)
    const double dx = (!std::isnan(novoX) && !std::isnan(pivo.Abci)) ? (novoX - pivo.Abci) : 0.0;
    const double dy = (!std::isnan(novoY) && !std::isnan(pivo.Orde)) ? (novoY - pivo.Orde) : 0.0;
    const double dz = (!std::isnan(novoZ) && !std::isnan(pivo.Cota)) ? (novoZ - pivo.Cota) : 0.0;

    // 1. Aplica a translação em todos os pontos
    for (Ponto& p : Pontos)
    {
        if (!std::isnan(p.Abci)) p.Abci += dx;
        if (!std::isnan(p.Orde)) p.Orde += dy;
        if (!std::isnan(p.Cota)) p.Cota += dz;
    }

    // 2. Aplica a translação na origem (P0) e no ponto diretor (P1) das semirretas
    // Nota: Se P1 representa ponto visado, translada; se for vetor unitário puro, avise para mantermos apenas P0.
    for (SemiReta& sr : SemiRetas)
    {
        if (!std::isnan(sr.P0.Abci)) sr.P0.Abci += dx;
        if (!std::isnan(sr.P0.Orde)) sr.P0.Orde += dy;
        if (!std::isnan(sr.P0.Cota)) sr.P0.Cota += dz;

        if (!std::isnan(sr.P1.Abci)) sr.P1.Abci += dx;
        if (!std::isnan(sr.P1.Orde)) sr.P1.Orde += dy;
        if (!std::isnan(sr.P1.Cota)) sr.P1.Cota += dz;
    }
}
} // namespace TP