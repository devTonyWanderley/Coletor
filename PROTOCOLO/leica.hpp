// =============================================================================
// Arquivo:      leica.hpp (C:DEV\Serial\PROTOCOLO\leica.hpp)
// Camada:       Protocolo
// Responsável:  Peculiaridades do equipamento.
// Dependências: ponte.hpp e STL C++20
// =============================================================================
#pragma once
#include "ponte.hpp"
#include <string_view>

namespace TP
{
class Leica : public Ponte
{
private:
    void IsolaEntities(std::vector<char>& buf);
    bool ProxLinha(std::string_view sv, size_t& pos, std::string_view& linha);
    void FechaEntidade(std::string_view tipoEnt, std::string_view layer, std::string_view texto,
                       double x, double y, double z, Ponto& pnt, bool& temPonto, Topografia& destino);
public:
    bool TraduzBuffer(std::vector<char>& buffer, Topografia& destino) override;
};
} // namespace TP