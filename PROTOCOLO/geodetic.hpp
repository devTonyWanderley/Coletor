// =============================================================================
// Arquivo:      geodetic.hpp (PROTOCOLO/geodetic.hpp)
// Camada:       Protocolo (Compartilhado entre top, Serial e Coletor)
// Responsável:  Peculiaridades do equipamento Geodetic GD5 / South NTS.
// Dependências: ponte.hpp, observacao_gd5.hpp e STL C++20.
// =============================================================================
#pragma once
#include "NUCLEO/ponte.hpp"
#include "PROTOCOLO/observacao_gd5.hpp"

namespace TP
{
class GD5 : public Ponte
{
private:
    static double DmsParaGraus(std::string_view dms) noexcept;
    void LimpaReceiver(std::vector<char>& buf);
    bool ProxRegistro(std::string_view sv, size_t& pos, std::string_view& reg);
    ObservacaoGd5 AnalisaRegistro(std::string_view reg);
    const Ponto* BuscaPonto(const Topografia& topo, std::string_view nome) const;

public:
    bool TraduzBuffer(std::vector<char>& buffer, Topografia& destino) override;
    std::string GerarBufferEnvio(const Topografia& origem) const override;
};
} // namespace TP
