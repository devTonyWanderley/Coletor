#include "COM/serial.hpp"
#include "PROTOCOLO/gd5_coleta.hpp"
#include "PROTOCOLO/ponte_gd5.hpp"

#ifdef __ANDROID__
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QMetaObject>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QVBoxLayout>
#include <QWidget>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>

namespace
{
QString FormatarVisivel(std::string_view bruto)
{
    QString out;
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
            out += QChar(c);
        }
    }
    return out;
}
} // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    QWidget janela;
    janela.setWindowTitle("Coletora GD5 (Teste USB)");

    auto* layout = new QVBoxLayout(&janela);

    auto* btnConectar = new QPushButton("1. Listar e Conectar USB", &janela);
    auto* btnMedir    = new QPushButton("2. Medir Distancia (Z32 + C)", &janela);
    btnConectar->setMinimumHeight(56);
    btnMedir->setMinimumHeight(64);
    btnMedir->setEnabled(false);

    auto* logView = new QPlainTextEdit(&janela);
    logView->setReadOnly(true);

    layout->addWidget(btnConectar);
    layout->addWidget(btnMedir);
    layout->addWidget(logView, 1);

    auto logar = [logView](const QString& msg) {
        QMetaObject::invokeMethod(logView, [logView, msg]() {
            logView->appendPlainText(msg);
        }, Qt::QueuedConnection);
    };

    const QString pastaDados = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(pastaDados);
    const QString caminhoRaw = pastaDados + "/captura_gd5_android.raw";

    TP::ConfigSerial cfg;
    cfg.baudRate = 9600;
    cfg.byteSize = 8;
    cfg.parity   = 0;
    cfg.stopBits = 0;

    std::string portaAtiva;
    std::unique_ptr<TP::PonteGd5> ponte;
    std::atomic<bool> parar{false};
    std::thread leitor;
    std::mutex mutexLinha;
    std::string acumulador;
    const std::string quadroAck = TP::Gd5Coleta::QuadroAck();

    QObject::connect(btnConectar, &QPushButton::clicked, [&]() {
        if (leitor.joinable())
        {
            parar.store(true);
            leitor.join();
            btnConectar->setText("1. Listar e Conectar USB");
            btnMedir->setEnabled(false);
            logar("[Sessao encerrada]");
            return;
        }

        const auto portas = TP::Serial::ListarPortas();
        if (portas.empty())
        {
            logar("[Nenhum dispositivo USB detectado]");
            return;
        }

        portaAtiva.clear();
        for (const auto& p : portas)
        {
            logar(QString("USB: %1 (%2)")
                      .arg(QString::fromStdString(p.nome),
                           p.livre ? "permissao OK" : "sem permissao"));
            if (portaAtiva.empty() && p.livre) portaAtiva = p.nome;
        }

        if (portaAtiva.empty())
        {
            logar("[Aceite a permissao USB no Android e toque novamente]");
            return;
        }

        ponte = std::make_unique<TP::PonteGd5>(portaAtiva, cfg);
        parar.store(false);
        acumulador.clear();

        leitor = std::thread([&, portaAtiva]() {
            const bool ok = TP::Serial::EscutarContinuo(
                portaAtiva,
                cfg,
                parar,
                [&](std::string_view bloco) {
                    QFile f(caminhoRaw);
                    if (f.open(QIODevice::WriteOnly | QIODevice::Append))
                    {
                        f.write(bloco.data(), static_cast<qint64>(bloco.size()));
                        f.flush();
                    }

                    logar(QString("[RX %1B] %2")
                              .arg(bloco.size())
                              .arg(FormatarVisivel(bloco)));

                    bool enviarAck = false;
                    {
                        std::lock_guard<std::mutex> lock(mutexLinha);
                        acumulador.append(bloco.data(), bloco.size());
                        std::size_t posLf = std::string::npos;
                        while ((posLf = acumulador.find('\n')) != std::string::npos)
                        {
                            const std::string linha = acumulador.substr(0, posLf + 1);
                            acumulador.erase(0, posLf + 1);

                            if (linha != quadroAck && linha.size() > 8)
                            {
                                enviarAck = true;
                                if (const auto obs = TP::Gd5Coleta::DecodificarLinha(linha))
                                {
                                    logar(QString("-> SD=%1m | HD=%2m | V=%3 | Hz=%4")
                                              .arg(obs->sdMetros, 0, 'f', 3)
                                              .arg(obs->hdMetros, 0, 'f', 3)
                                              .arg(obs->vGraus, 0, 'f', 5)
                                              .arg(obs->hzGraus, 0, 'f', 5));
                                }
                            }
                        }
                    }

                    if (enviarAck && ponte)
                    {
                        ponte->Enviar(TP::ComandoGd5::ConfirmarAck);
                        logar("[TX ACK]");
                    }
                });

            if (!ok) logar("[Falha ao abrir interface USB]");
        });

        btnConectar->setText("1. Desconectar USB");
        btnMedir->setEnabled(true);
        logar("[Escutando em 9600 8N1]");
    });

    QObject::connect(btnMedir, &QPushButton::clicked, [&]() {
        if (!ponte) return;
        logar("[TX Z32 + C]");
        ponte->Enviar(TP::ComandoGd5::ModoSdRapida);
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        ponte->Enviar(TP::ComandoGd5::DispararMedicao);
    });

    QObject::connect(&app, &QCoreApplication::aboutToQuit, [&]() {
        parar.store(true);
        if (leitor.joinable()) leitor.join();
    });

    janela.show();
    return app.exec();
}

#else

#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>

namespace
{
void ImprimirBloco(std::string_view bloco)
{
    for (unsigned char c : bloco)
    {
        if (c == '\r') std::cout << "<CR>";
        else if (c == '\n') std::cout << "<LF>\n";
        else if (c < 0x20 || c >= 0x7F) std::printf("<%02X>", c);
        else std::cout << static_cast<char>(c);
    }
    std::cout << std::flush;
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
    TP::PonteGd5 ponte(portaEscolhida, cfg);
    const std::string quadroAck = TP::Gd5Coleta::QuadroAck();

    std::ofstream logBruto("captura_gd5.raw", std::ios::binary | std::ios::app);
    std::atomic<bool> parar{false};
    std::mutex mutexLinha;
    std::string acumulador;

    std::thread leitor([&]() {
        TP::Serial::EscutarContinuo(
            portaEscolhida,
            cfg,
            parar,
            [&](std::string_view bloco) {
                logBruto.write(bloco.data(), static_cast<std::streamsize>(bloco.size()));
                logBruto.flush();
                ImprimirBloco(bloco);

                bool enviarAck = false;
                {
                    std::lock_guard<std::mutex> lock(mutexLinha);
                    acumulador.append(bloco.data(), bloco.size());
                    std::size_t posLf = std::string::npos;
                    while ((posLf = acumulador.find('\n')) != std::string::npos)
                    {
                        const std::string linha = acumulador.substr(0, posLf + 1);
                        acumulador.erase(0, posLf + 1);
                        if (linha != quadroAck && linha.size() > 8)
                        {
                            enviarAck = true;
                            if (const auto obs = TP::Gd5Coleta::DecodificarLinha(linha))
                            {
                                std::printf("\n[OK] SD=%.3fm | HD=%.3fm | V=%.5f | Hz=%.5f\n",
                                            obs->sdMetros,
                                            obs->hdMetros,
                                            obs->vGraus,
                                            obs->hzGraus);
                            }
                        }
                    }
                }
                if (enviarAck) ponte.Enviar(TP::ComandoGd5::ConfirmarAck);
            });
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(600));
    ponte.Enviar(TP::ComandoGd5::ModoSdRapida);
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    ponte.Enviar(TP::ComandoGd5::DispararMedicao);
    std::this_thread::sleep_for(std::chrono::milliseconds(6000));

    parar.store(true);
    if (leitor.joinable()) leitor.join();
    return 0;
}
#endif
