#include "COM/serial.hpp"
#include "Protocolo/ponte_gd5.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace
{
std::string FormatarVisivel(std::string_view bruto)
{
    std::string out;
    out.reserve(bruto.size() * 2);
    for (unsigned char c : bruto)
    {
        if (c == '\r') out += "<CR>";
        else if (c == '\n') out += "<LF>";
        else if (c < 0x20 || c >= 0x7F)
        {
            char hex[8];
            std::snprintf(hex, sizeof(hex), "<%02X>", c);
            out += hex;
        }
        else
        {
            out.push_back(static_cast<char>(c));
        }
    }
    return out;
}
} // namespace

int main()
{
    const auto portas = TP::Serial::ListarPortas();
    std::string portaEscolhida;
    for (const auto& p : portas)
    {
        if (p.livre)
        {
            portaEscolhida = p.nome;
            break;
        }
    }

    if (portaEscolhida.empty())
    {
        std::cout << "Nenhuma porta COM livre.\n";
        return 1;
    }

    TP::ConfigSerial cfg;
    cfg.baudRate = 9600;
    cfg.byteSize = 8;
    cfg.parity   = 0;
    cfg.stopBits = 0;

    TP::PonteGd5 ponte(portaEscolhida, cfg);
    const std::string ackEsperado = TP::PonteGd5::MontarQuadro("\x06");

    std::ofstream relatorio("descoberta_gd5.log", std::ios::trunc);
    if (!relatorio)
    {
        std::cout << "Falha ao criar descoberta_gd5.log.\n";
        return 1;
    }

    std::atomic<bool> parar{false};
    std::mutex mutexRx;
    std::string bufferRx;

    std::thread leitor([&]() {
        TP::Serial::EscutarContinuo(
            portaEscolhida,
            cfg,
            parar,
            [&](std::string_view bloco) {
                std::lock_guard<std::mutex> lock(mutexRx);
                bufferRx.append(bloco.data(), bloco.size());
            });
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(600));

    std::vector<std::string> aceitos;
    std::cout << "Sondando Z00..Z59 em " << portaEscolhida << " (sem enviar C)...\n" << std::flush;

    for (int n = 0; n <= 59; ++n)
    {
        char codigo[4];
        std::snprintf(codigo, sizeof(codigo), "Z%02d", n);

        {
            std::lock_guard<std::mutex> lock(mutexRx);
            bufferRx.clear();
        }

        if (!ponte.EnviarExperimental(codigo))
        {
            std::cout << codigo << " -> falha de escrita\n";
            relatorio << codigo << " -> falha de escrita\n";
            break;
        }

        std::string resposta;
        for (int t = 0; t < 35; ++t)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            std::lock_guard<std::mutex> lock(mutexRx);
            if (bufferRx.find('\n') != std::string::npos)
            {
                resposta = bufferRx;
                bufferRx.clear();
                break;
            }
        }

        if (!resposta.empty())
        {
            const bool ehAck = (resposta == ackEsperado);
            const std::string visivel = FormatarVisivel(resposta);
            std::cout << "  [RESP] " << codigo << " -> " << visivel
                      << (ehAck ? " (ACK)" : " (OUTRO)") << '\n' << std::flush;
            relatorio << codigo << " -> " << visivel
                      << (ehAck ? " (ACK)" : " (OUTRO)") << '\n';
            relatorio.flush();

            if (ehAck) aceitos.emplace_back(codigo);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(120));
    }

    // Restaura o modo rapido ja validado (Z32) ao encerrar
    ponte.Enviar(TP::ComandoGd5::ModoSdRapida);
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    parar.store(true);
    if (leitor.joinable()) leitor.join();

    std::cout << "\nResumo de codigos com ACK (" << aceitos.size() << "): ";
    for (const auto& c : aceitos) std::cout << c << ' ';
    std::cout << "\nRelatorio completo em descoberta_gd5.log.\n";
    return 0;
}
