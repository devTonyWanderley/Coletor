// =============================================================================
// Arquivo:      main.cpp (C:\DEV\Coletor\main.cpp)
// Camada:       Aplicação de Campo (Android)
// Dependências: COM/serial_coletor.hpp, PROTOCOLO/gd5_coleta.hpp, ponte_gd5.hpp
// =============================================================================
#include "COM/serial_coletor.hpp"
#include "PROTOCOLO/gd5_coleta.hpp"
#include "PROTOCOLO/ponte_gd5.hpp"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QMetaObject>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTimer>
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
    janela.setWindowTitle("Coletora GD5");

    auto* layout = new QVBoxLayout(&janela);

    auto* btnConectar = new QPushButton("1. Listar e Conectar USB", &janela);
    auto* btnMedir    = new QPushButton("2. Medir Distancia (Z34 + C)", &janela);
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

    TP::SerialColetor serialColetor;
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
            ponte.reset();
            btnConectar->setText("1. Listar e Conectar USB");
            btnMedir->setEnabled(false);
            logar("[Sessao encerrada]");
            return;
        }

        const auto portas = TP::PortaSerial::ListarPortas();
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

        ponte = std::make_unique<TP::PonteGd5>(serialColetor, portaAtiva, cfg);
        parar.store(false);
        acumulador.clear();

        leitor = std::thread([&, portaAtiva]() {
            const bool ok = serialColetor.EscutarContinuo(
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
                                    logar(QString("-> SD=%1m | HD=%2m | Z=%3 | Az=%4 | T=%5C | P=%6mm | %7ppm")
                                              .arg(obs->sdMetros, 0, 'f', 3)
                                              .arg(obs->hdMetros, 0, 'f', 3)
                                              .arg(obs->zenitalGraus, 0, 'f', 5)
                                              .arg(obs->azimuteGraus, 0, 'f', 5)
                                              .arg(obs->tempCelsius)
                                              .arg(obs->constanteMm)
                                              .arg(obs->ppm));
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
            else logar("[Escuta encerrada]");
        });

        btnConectar->setText("1. Desconectar USB");
        btnMedir->setEnabled(true);
        logar("[Escutando em 9600 8N1]");
    });

    QObject::connect(btnMedir, &QPushButton::clicked, [&]() {
        if (!ponte) return;
        logar("[TX Z34 + C]");
        ponte->Enviar(TP::ComandoGd5::ModoSdPrecisa);

        QTimer::singleShot(300, &janela, [&]() {
            if (ponte) ponte->Enviar(TP::ComandoGd5::DispararMedicao);
        });

        QTimer::singleShot(3800, &janela, [&]() {
            if (ponte)
            {
                logar("[TX Ea]");
                ponte->Enviar(TP::ComandoGd5::LerUltimaMedicao);
            }
        });

        QTimer::singleShot(4600, &janela, [&]() {
            if (ponte)
            {
                logar("[TX Da]");
                ponte->EnviarExperimental("Da");
            }
        });
    });

    QObject::connect(&app, &QCoreApplication::aboutToQuit, [&]() {
        parar.store(true);
        if (leitor.joinable()) leitor.join();
    });

    janela.show();
    return app.exec();
}
