// =============================================================================
// Arquivo:      leica.cpp (C:DEV\Serial\PROTOCOLO\leica.cpp)
// Camada:       Protocolo
// Responsável:  Peculiaridades do equipamento.
// Dependências: leica.hpp e STL C++20
// =============================================================================
#include "leica.hpp"
#include <cstring>
#include <iostream>

namespace TP
{
bool Leica::TraduzBuffer(std::vector<char>& buffer, Topografia& destino)
{
    //(void)destino; // Ainda não preenchemos na Etapa 1
    IsolaEntities(buffer);
    if (buffer.empty()) return false;
    std::string_view sv(buffer.data(), buffer.size());
    size_t pos = 0;
    std::string_view linCod, linVal;
    std::string_view tipoEnt, layer, texto;
    double x = std::numeric_limits<double>::quiet_NaN();
    double y = std::numeric_limits<double>::quiet_NaN();
    double z = std::numeric_limits<double>::quiet_NaN();
    Ponto pnt;
    bool temPonto = false;
    while (ProxLinha(sv, pos, linCod) && ProxLinha(sv, pos, linVal))
    {
        int cod = ParaInt(linCod);
        if(cod == 0)
        {
            FechaEntidade(tipoEnt, layer, texto, x, y, z, pnt, temPonto, destino);
            tipoEnt = Trim(linVal);
            layer = {};
            texto = {};
            x = y = z = std::numeric_limits<double>::quiet_NaN();
        }
        else
        {
            switch (cod)
            {
            case 8:  layer = Trim(linVal); break;
            case 1:  texto = Trim(linVal); break;
            case 10: x = ParaDouble(linVal); break;
            case 20: y = ParaDouble(linVal); break;
            case 30: z = ParaDouble(linVal); break;
            default: break;
            }
        }
    }
    // Fecha a última entidade do arquivo e salva o último ponto
    FechaEntidade(tipoEnt, layer, texto, x, y, z, pnt, temPonto, destino);
    if(temPonto) destino.Pontos.push_back(std::move(pnt));
    return !destino.Pontos.empty();
}

bool Leica::ProxLinha(std::string_view sv, size_t& pos, std::string_view& linha)
{
    while (pos < sv.size())
    {
        // Procura o primeiro \r ou \n
        size_t fimLinha = sv.find_first_of("\r\n", pos);
        if (fimLinha == std::string_view::npos) {
            linha = sv.substr(pos);
            pos = sv.size();
        } else {
            linha = sv.substr(pos, fimLinha - pos);
            pos = fimLinha + 1;
            // Se era \r\n (Windows), pula também o \n para não gerar linha falsa
            if (sv[fimLinha] == '\r' && pos < sv.size() && sv[pos] == '\n') {
                ++pos;
            }
        }

        // Se a linha não estiver totalmente vazia, retorna ela
        if (!linha.empty()) {
            return true;
        }
    }
    return false;
}

void Leica::IsolaEntities(std::vector<char> &buf)
{
    if(buf.empty()) return;
    std::string_view sv(buf.data(), buf.size());
    size_t posEntities = sv.find("ENTITIES");
    if(posEntities == std::string_view::npos)
    {
        buf.clear();
        return;
    }
    size_t inicio = sv.find('0', posEntities);
    if(inicio == std::string_view::npos)
    {
        buf.clear();
        return;
    }
    size_t posEndsec = sv.find("ENDSEC", inicio);
    if(posEndsec == std::string_view::npos)
    {
        buf.clear();
        return;
    }
    size_t fim = posEndsec;
    while (fim > inicio && (buf[fim - 1] == '\n' || buf[fim - 1] == '\r' || buf[fim - 1] == ' ' || buf[fim - 1] == '0')) --fim;
    size_t tamUtil = fim - inicio;
    std::memmove(buf.data(), buf.data() + inicio, tamUtil);
    buf.resize(tamUtil);
}

void Leica::FechaEntidade(std::string_view tipoEnt, std::string_view layer, std::string_view texto,
                          double x, double y, double z, Ponto& pnt, bool& temPonto, Topografia& destino)
{
    if(tipoEnt == "INSERT" && layer == "POINT")
    {
        if (temPonto) destino.Pontos.push_back(std::move(pnt));
        pnt = Ponto();
        pnt.Abci = x;
        pnt.Orde = y;
        pnt.Cota = z;
        temPonto = true;
    }
    else if(tipoEnt == "TEXT" && temPonto)
    {
        bool mesmaPos = (std::abs(x - pnt.Abci) < 0.001) && (std::abs(y - pnt.Orde) < 0.001);
        if(mesmaPos && !texto.empty())
        {
            std::string strVal(texto);
            if (layer == "PT_ID") pnt = Ponto(strVal.c_str(), pnt.Atri, pnt.Abci, pnt.Orde, pnt.Cota);
            else if (layer == "CODE") pnt = Ponto(pnt.Nome, strVal.c_str(), pnt.Abci, pnt.Orde, pnt.Cota);
        }
    }
}
} // namespace TP