# Velvet String Studio

Instrumento virtual de guitarra para Windows x64, desenvolvido em C++ com JUCE. Inclui VST3 e aplicação independente.

## Instalação no Windows

1. Na execução de Windows Build no GitHub Actions, descarregue os pacotes Velvet-String-Studio-Windows-x64 e Velvet-String-Studio-Sample-Bank.
2. Extraia os dois pacotes. Feche a sua DAW.
3. Na pasta do banco, execute **Install Sample Bank.cmd**. Mantenha SampleBank.zip ao lado do instalador. O banco ocupa espaço adicional depois de extraído.
4. Copie a pasta **Velvet String Studio.vst3** para `C:\Program Files\Common Files\VST3`. O Windows pode pedir autorização de administrador.
5. Abra a DAW e atualize a lista de plugins, se necessário. Selecione Velvet String Studio e envie notas MIDI.

O banco atual é instalado em `%APPDATA%\Velvet String Studio\SampleBankV2`. Uma instalação anterior permanece intacta. A aplicação independente encontra-se no pacote Windows.

## Instrumentos e controlo

O seletor oferece duas guitarras elétricas, nylon e aço. As guitarras acústicas usam três níveis de toque e notas gravadas ao longo da extensão disponível. Brilho, amortecimento, efeitos, articulações e padrões rítmicos podem ser ajustados na interface. O arpejo e as batidas seguem o andamento da DAW quando disponível.

O indicador do banco mostra o estado de carregamento. Se o banco estiver ausente, o instrumento usa o som sintetizado de reserva. Se estiver parcial, verifique se o pacote foi extraído e instalado por completo. Os ficheiros de áudio são carregados na memória e podem exigir vários GB de RAM.

## Verificação

O build executa testes de leitura e reprodução das amostras, cobertura de notas e níveis de toque das acústicas, efeitos e ritmo. A comparação auditiva com uma produção musical exige escuta e ajuste na DAW.

As licenças dos bancos acompanham o pacote de amostras.
