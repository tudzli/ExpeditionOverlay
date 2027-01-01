# ExpeditionOverlay

[English](README.md)

Overlay para as Expeditions do **Path of Exile 2**, para Windows. Lê na tela as runas, recomenda a linha de cada Vestígio, mostra o valor estimado das recompensas, desenha uma sugestão de rota e põe nota nos rumores do Atlas. Quem escolhe e põe os explosivos é você.

Este produto não é afiliado nem endossado pela Grinding Gear Games de forma alguma (*This product isn't affiliated with or endorsed by Grinding Gear Games in any way*).

## Antes de usar: gerador de rotas e sua conta
- **A rota é uma sugestão, não uma garantia.** Ela não promete a melhor rota nem o loot, e os pesos das runas são estimativas do programa, não dados do jogo. A leitura da tela pode falhar: confira o desenho antes de pôr os explosivos.
- **Risco para a conta:** as [regras da GGG para programas de terceiros](https://www.pathofexile.com/developer/docs) dizem que ler a tela só pode ser feito uma vez a cada tecla que você aperta. **Este programa lê sozinho, várias vezes por segundo, e portanto não cumpre essa regra.** Ele não envia teclas nem cliques, mas isso não tira o risco. Use por sua conta e risco.
- **Sem assinatura digital:** o Windows pode mostrar "O Windows protegeu o computador". Se você baixou daqui e confia, clique em "Mais informações" e "Executar assim mesmo". Antivírus também pode desconfiar.

## Requisitos: ajuste o jogo antes

**Nos ajustes do mapa do jogo, use:**

| Ajuste | Valor |
|---|---|
| Map Zoom | 0% |
| Map Transparency | 100% |
| Landscape Transparency | 0% |

![Ajustes do mapa no jogo: Landscape Transparency 0%, Map Transparency 100%, Map Zoom 0%](images/map-settings.png)

O programa lê os ícones do mapa; use esses valores para as etiquetas e as rotas. Ele não confere nem altera esses ajustes.

Também depende de: Windows 64 bits (em processadores com AVX2 o programa usa automaticamente um caminho mais rápido; nos outros, o padrão); jogo na janela ativa, com o nome `Path of Exile 2`; **jogo em inglês**; e o arquivo `logs\Client.txt` para saber a área (sem ele as recomendações funcionam, mas o gerador de rotas e os rumores do Atlas ficam indisponíveis). Use tela cheia em janela (ou janela). Feito para **1920x1080**: em telas menores o resultado não é confiável. Em 1280x800 o detonador e o personagem não são achados (sem rota) e aparecem marcas falsas no mapa; perto de 760 pixels de altura as runas podem não ser lidas.

## Rumores do Atlas
No refúgio ou na cidade, com a janelinha **Uncharted Waters / Island Rumours** à vista, cada frase ganha ao lado a nota e o que faz (S/A verde, B amarelo, C laranja, D/F vermelho). Some junto com a janela. Liga e desliga em **Opções > Mapa**. Notas: [exphelper.net](https://exphelper.net).

Nove frases foram conferidas em prints reais: `It's dry at least`, `Cold as ice`, `Nothin' to drink`, `Sulphite!`, `Bleak and awful`, `End of the circle`, `Endless cliffs`, `Warm but risky` e `Unknown ruins`. As outras onze são lidas montando a frase com letras recortadas dessas nove. Na dúvida aparece um `?` cinza, e um recorte pequeno daquela linha é guardado na pasta `rumores`, dentro da pasta de dados (até 30 arquivos); nada é enviado. Nota e texto podem ser mudados no `rumores.txt` da pasta de dados (criado na primeira vez que a janela aparece); uma frase acrescentada ali também é tentada letra por letra. Os rumores precisam do registro `Client.txt` do jogo, que diz ao programa que você está fora de um mapa.

## Três tamanhos
Em **Opções > Programa** dá para ajustar o tamanho (90% a 150%) e a transparência (0% a 40%) do painel; o botão direito no ícone perto do relógio abre Mostrar, Runas, Opções e Sair; na primeira abertura aparece um guia curto. Os três botões no topo trocam o tamanho com um clique; **Runas** e **Opções** funcionam em todos e, ao fechar, voltam ao tamanho escolhido. O programa reabre no último tamanho e lugar.

| Tamanho | O que aparece |
|---|---|
| **Inteiro** (três riscos) | Tudo: recomendação, runas propagando, gerador de rotas, preços no refúgio. |
| **Essencial** (dois riscos) | Barra de estado e, durante a Expedição, uma barra de rota curta: **Gerar rota**, **Apagar** e `8/8 · valor`. Avisos e **Estou no detonador** só quando precisa. |
| **Mínimo** (um risco) | Uma barra só. Sem gerador de rota: passar para ele apaga a rota desenhada. |

- As marcas de runas sobre o jogo e os rumores do Atlas continuam nos três tamanhos; por isso a leitura da tela também continua no Mínimo.
- A bolinha é verde quando está tudo certo, laranja quando há um aviso e cinza enquanto espera o jogo.
- O botão antigo de minimizar virou o Mínimo. O painel só se esconde por completo depois de **Detonate Explosives**; volta na próxima área ou com um clique no ícone ao lado do relógio.

## Instalar
1. Baixe o `ExpeditionOverlay.exe` na página [Releases](https://github.com/tudzli/ExpeditionOverlay/releases/latest).
2. Coloque onde quiser, até na área de trabalho (não em "Arquivos de Programas", senão ele não consegue se atualizar).
3. Abra e use o jogo em tela cheia em janela ou em janela. Tudo o que ele grava vai para a pasta de dados, `%LOCALAPPDATA%\ExpeditionOverlay` (opções em `ExpeditionOverlay.ini`, preços em `precos.txt`, lista de rumores em `rumores.txt`); **Options > Program > Open data folder** abre a pasta. Se você usava uma versão anterior e vai baixar à mão, troque o exe antigo **na mesma pasta** antes da primeira abertura. A primeira abertura copia os arquivos da pasta `configs` ao lado do exe; nada é apagado, então depois você pode remover essa pasta. Se não der para usar a pasta de dados, o programa usa `configs` ao lado do exe. O programa começa em inglês; para português, vá em **Options > Program** e escolha **Brazilian Portuguese** (a escolha fica salva). Quem atualiza da 1.0.0 vê o programa passar para inglês uma vez, na primeira abertura.

A lista completa de funções, o que o programa lê e acessa, como o cálculo é feito e os limites conhecidos estão no [README em inglês](README.md). Créditos em [AVISOS.md](AVISOS.md).

## Relatar um problema
O programa mantém um registro de erros curto, `error-log.txt`, na pasta de dados (`%LOCALAPPDATA%\ExpeditionOverlay`), com as últimas 10 sessões. **Ele fica só no seu PC; nada é enviado.** Para relatar um problema, clique em **Options > Program > Copy error report** e cole na mensagem. Se o programa fechar sozinho, abra de novo antes de copiar.

## Preços
Com o programa aberto, os preços são atualizados a cada 5 minutos, só no refúgio, na cidade ou com o jogo fechado (cerca de 6 MB por atualização, antes da compressão).

## Licença
Copyright (c) 2026 tudzli. Licença [PolyForm Strict 1.0.0](LICENSE.md). Em resumo: você pode usar o app para fins pessoais e não comerciais. Não pode redistribuir ou republicar, alterar, criar versões derivadas nem usar comercialmente. Este resumo não substitui o texto da licença, que está em inglês. Partes de terceiros e imagens do jogo seguem os próprios termos (veja [AVISOS.md](AVISOS.md)).
