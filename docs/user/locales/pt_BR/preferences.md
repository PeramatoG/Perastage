# Preferências

Abra **Edit → Preferences**. As alterações pendentes são mantidas ao mudar de categoria. **Apply** salva sem fechar, **OK** salva e fecha e **Cancel** descarta as alterações feitas desde a última aplicação.

## General

- **Language:** escolha o idioma da interface; reinicie o Perastage para aplicá-lo.
- **Units:** escolher unidades de distância e peso. As alterações unitárias aplicam-se imediatamente.
- **Updates:** com **Check on startup (recommended)**, o Perastage verifica as atualizações no máximo uma vez a cada 24 horas. Você pode ocultar os lembretes de uma versão específica. **Manual only** desativa a verificação ao iniciar. Para verificar manualmente, use **Help → Check for Updates**.

As instalações diretas só notificam sobre versões estáveis do GitHub que alteram o primeiro ou o segundo número da versão. A Microsoft Store gerencia as atualizações da edição da loja. **Ajuda → Verificar atualizações** abre a loja ou oferece a página oficial se o aplicativo não abrir.

Escolha italiano ou português do Brasil em **Idioma** e reinicie o Perastage para mudar o idioma da interface e da ajuda offline.

### Cache

Escolha um tamanho, um valor personalizado em MiB ou Ilimitado. O limite inicial é 5 GB. LRU remove primeiro as entradas sem uso há mais tempo e FIFO as criadas primeiro. Ambos visam cerca de 90% de ocupação. Parar de armazenar em cache preserva as entradas e ignora gravações que ultrapassariam o limite. Aplicar também ativa limites menores. Os avisos no registro são opcionais.

**General → Cache** mostra a localização do cache somente leitura e o uso atual do disco. **Open Cache Folder** abre a pasta no seu gerenciador de arquivos do sistema. **Clear Cache...** pede confirmação e exclui imediatamente caches Perastage regeneráveis, independentemente de Apply, OK ou Cancelar. A geometria é reconstruída conforme necessário; o catálogo do GDTF é baixado novamente quando online. Configuração, logs, credenciais, bibliotecas, arquivos GDTF, dicionários e projetos são preservados. Se alguns arquivos não puderem ser excluídos, o Perastage relata a falha e atualiza o tamanho mostrado. Caches persistentes ao vivo sob o diretório de dados de aplicativos por usuário em `cache/`, em vez de além dos ativos de origem.

## Importação

**Rider Import** controles **Auto patch after import**, camadas automáticas por posição ou tipo de refletor, e alturas, posições e margens LX padrão. Campos de distância seguem as configurações da unidade. Ver [Criar a partir de texto](create-from-text.md).

## Visualizador

### 3D Visualizador

Escolha a apresentação de renderização e **Performance → Model detail**:

- **Standard** (padrão) exibe a geometria disponível primeiro e prepara detalhes reduzidos enquanto está ocioso.
- **Low** simplifica modelos pesados de forma mais agressiva e sempre usa proxies de navegação.
- **High** mostra todos os detalhes de autoria disponíveis.

**Use a simplified proxy while navigating** está habilitado por padrão no Standard e automático em Low. Alta preserva detalhes estáticos completos; você pode desativar seu proxy de navegação para inspeção de detalhes completos. Proxies disponíveis simplificam temporariamente luminárias não selecionadas durante a navegação rápida e, em seguida, restauram os detalhes escolhidos. Cenas grandes preenchem progressivamente para que você possa começar a navegar antes que cada modelo esteja pronto. Aplicar alterações na próxima redesenho sem reabrir o projeto. A geometria da fonte, os recursos GDTF, os símbolos 2D e a geometria exportada permanecem inalterados.

Durante o carregamento, a barra de status inferior esquerdo mostra solicitações de recursos concluídas, o total e uma porcentagem. Nova geometria aparece automaticamente, sem mover a câmera. Carregar pausas durante a navegação e retoma a partir da mesma posição depois. Uma mensagem de preparação separada abrange os proxies de navegação; **Ready** aparece após a atualização final da cena. Se um recurso não estiver disponível, a barra de status aponta para o Console ao carregar terminar.

O fechamento do aplicativo pausa o trabalho da viewport antes de perguntar se deve salvar. **Cancel** retoma o carregamento pendente; confirmando o fechamento descarta a preparação restante do tempo de execução.

### Seleção e movimento

**Invert vertical panning in 2D Viewer** inverte o deslocamento vertical com o mouse nas vistas ortográficas independentes. A opção vem desativada. O arraste de objetos e o zoom mantêm as direções habituais.

Escolha quais tipos de objeto movem seu grupo de raiz contendo durante as transformações de mouse, Console e Ímã. Treliças agrupadas movem seu grupo por padrão; luminárias, suportes e objetos de cena se movem de forma independente. Seleção direta de grupo move o grupo. As edições de tabela afetam apenas o objeto editado.

**Show anchor references while moving or inserting elements** exibe âncoras de ímã compatíveis durante o movimento ou inserção. Esses guias não são conteúdo de cena ou exportação. Alterar preferências de movimento não altera a hierarquia do projeto nem marcá-lo como editado.

### Pontos de Foco

**Automatic focusing** defaults para **Conventional fixtures only**. Este modo visa luminárias que têm Pan ou Tilt virtual adequado e exclui qualquer refletor com DMX Pan físico ou Tilt. **All compatible fixtures** também avalia a articulação física. **Disabled** restaura a visão de autor enquanto mantém as atribuições do Ponto de Foco.

**Rotate complete fixture model when suitable articulation is unavailable** está desligado por padrão. Requer uma direção de feixe confiável e pode girar componentes de montagem. Não pode estender os limites de movimento físico de um dispositivo.

**Focus lines** pode ser escondido, mostrado para luminárias e pontos selecionados, ou mostrado para todos os links visíveis. Amber marca um link onde o feixe não é conhecido por atingir o alvo. As linhas são guias de viewport. Os símbolos técnicos mantêm a orientação da instalação. Propriedades do objeto mostra status de mira e ângulos sob **Focus orientation**.

MVR e PSTG mantêm as matrizes de instalação originais, referências GDTF e Focus. Perastage calcula a pose ao exibir a cena. Outras aplicações podem interpretar o mesmo Ponto de Foco de forma diferente.

## Interface

### Tabelas

Abra **Preferences → Interface → Tables** e escolher Luminárias, Treliças, Suportes, Objetos ou Camadas. Marque as colunas para mostrar, use **Up** e **Down** para alterar sua ordem, e insira uma largura em pixels lógicos. A visualização mostra os cabeçalhos visíveis. Mantenha pelo menos uma coluna visível. As camadas sempre mostram seu nome.

Use o seletor acima da tabela para alternar predefinições imediatamente. A engrenagem abre o mesmo editor e fornece **Save as Preset**, **Manage Presets** e **Reset to Defaults**. **Default** restaura a apresentação original. **All** mostra cada coluna. **Essential** e as outras predefinições de fábrica oferecem layouts mais curtos para tarefas específicas.

Mantenha até cinco predefinições nomeadas por tabela. Edições para uma predefinição salva produzem a **Custom** layout de trabalho. Uso **Update preset** para substituir o instantâneo salvo, ou **Save As** para manter uma cópia separada. As predefinições de comutação substituim o layout de trabalho. Redefinir restaura o padrão e mantém as predefinições salvas. A apresentação da tabela segue suas preferências de usuário em todos os projetos. As seleções de impressão e CSV permanecem independentes, incluindo colunas ocultas.

### Imprimir tabelas e exportar CSV

Em **Arquivo → Imprimir tabela** ou **Exportar CSV**, a tabela ativa já está marcada. Para uma tabela, escolha e ordene as colunas. Ao selecionar várias tabelas, são incluídas todas as linhas, mesmo de objetos ocultos na vista, e todas as colunas exportáveis. **Selecionar tudo** inclui as sete tabelas. Cada uma começa em uma nova página impressa. Para vários CSV, escolha uma pasta e confira os arquivos a substituir. Cada tabela gera um arquivo UTF-8 com valores separados por vírgulas.

## Formatos

### Recursos do GDTF

Preferências do GDTF gerenciam credenciais de compartilhamento. O Perastage armazena automaticamente símbolos Top/Front/Side/Bottom em PSTG. Salve o projeto para reter símbolos gerados e substituições de usuários; eles não se tornam recursos de GDTF ou MVR. O Editor de Refletores inspeciona SVGs de autoria por Modelo e preserva seus bytes e offsets. As edições explícitas de propriedade física permanecem disponíveis.

### Importação e exportação MVR

**Automatically close the GDTF download window when finished** está desligado por padrão, inclusive para instalações existentes. Após o download, a fila mantém seus status finais, cores, progresso e resumo visíveis até que você clique **OK** ou fechar a janela. A importação continua então. Ative esta opção para continuar automaticamente quando a fila terminar. Durante os downloads, **Cancel** ou a janela fechar solicitações de botões cancelamento; downloads concluídos são mantidos e os refletores restantes usam os fallbacks existentes. Essa preferência é salva em reinicializações e independente das credenciais do GDTF Share.

**Truss geometry export mode** oferece:

- **Standard MVR representation** (padrão): preservar referências de símbolos importados sempre que possível.
- **Direct Geometry3D for truss symbols:** expandir referências de símbolos de trelismo para receber aplicações que precisam de geometria direta.

Ambos escrevem saída compatível com MVR 1.6. Os salvamentos do projeto mantêm a representação padrão. As opções de importação são descritas em [Abrir arquivos MVR](opening-mvr-files.md).

A exportação normal sempre usa MVR canônico, combinando `scene.mvr` salvo em PSTG para o mesmo estado de cena. Para criar um arquivo alternativo, ative **Use compatibility export for this file** na caixa de diálogo de exportação e escolha a representação. A preferência salva sugere essa escolha; não permite a exportação de compatibilidade automaticamente. Direct Geometry3D expande as referências de tress Symbol/Symdef sem alterar a cena do projeto ou seus identificadores.
