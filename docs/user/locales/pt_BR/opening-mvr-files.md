# Abrir arquivos MVR

## Abrir ou importar

Use **File → Import MVR...** e escolher:

- **Open as new project** para substituir a cena após as verificações habituais de projeto não salvo.
- **Merge into current project** para adicionar conteúdo enquanto mantém seu trabalho existente.

Abrindo um `.mvr` diretamente através de inicialização ou uma associação de arquivos de sistema operacional suportada abre-o como um novo projeto. Cancelar a escolha de importação deixa o projeto atual inalterado.

Reveja a cena importada em [2D/3D](views.md) e as tabelas Fixtures, Trusses, Supports e Objects. Use o [Inspetor](inspector.md) para examinar um pacote sem importá-lo.

## Arraste e solte em uma janela de visualização de cena

Arraste arquivos do seu gerenciador de arquivos do sistema para o **2D Viewport** ou **3D Viewport**.

- **3DS / GLB / OBJ** Solte os modelos separadamente dos outros arquivos. Confirme cada posicionamento na vista de destino. O projeto copia os recursos locais e converte OBJ em GLB. Mantenha as dependências na pasta do modelo.
- **TXT / PDF** Solte um único arquivo para revisar e editar em Criar a partir de texto. Só Aplicar cria objetos. PDFs digitalizados precisam de uma camada de texto.
- **GDTF** abre **Add Fixture** com colocação contínua habilitada. Confirme as configurações e clique no viewport de recebimento para colocar cada refletor. Pressione Escape ou clique com o botão direito para terminar e remova a visualização não colocada. Claro **Place continuously in the viewer** para usar uma quantidade fixa. O projeto mantém sua própria cópia da definição.
- **MVR** abre a escolha normal para abrir como um novo projeto ou se fundir no projeto atual. Objetos importados mantêm suas coordenadas originais.
- **PSTG** abre o projeto, com o prompt de salvamento habitual quando o projeto atual tiver alterações.

Solte um arquivo de projeto de cada vez, ou solte vários GDTFs juntos. Após cada fluxo de trabalho do GDTF, escolha se deseja continuar com o próximo arquivo ou cancelar o resto. Os refletores já colocados ficam no local. Termine qualquer colocação ativa antes de iniciar outra queda.
As propriedades mostram a geometria das cotas e as distâncias medidas arredondadas ao milímetro mais próximo. Pés decimais são aproximados. Selecione uma única tela de vídeo editável e ajuste a largura, altura ou profundidade em Geometria sem movê-la.

## Mesclar conflitos

Quando os UUIDs colidirem, escolha se deseja criar novos UUIDs para objetos de entrada (o padrão, manter ambas as cenas), substituir objetos de projeto correspondentes ou pular objetos de colisão de entrada.

Quando um nome de tipo de refletor se refere a uma definição ou modo GDTF diferente, escolha a definição de projeto atual, mantenha a definição importada sob um tipo renomeado ou cancele a mesclagem. Uma mesclagem cancelada ou falha restaura o projeto atual.

Endereços de patch DMX duplicados são avisos não bloqueados no Console. Revise e corrija o patch após a fusão.

## Camadas

As camadas importadas conservam seus UUIDs MVR, incluindo camadas e camadas sem nome com o mesmo nome. A lista de camadas adiciona um UUID aos rótulos quando necessário para distinguir essas camadas. A renomeação de uma camada mantém seus objetos atribuídos a ela e a exportação preserva o nome da camada de autoria independentemente dessa etiqueta de exibição.

As elevações de camada MVR de autoria são mantidas ao salvar e reabrir um projeto ou exportar MVR. Os objetos mantêm sua colocação mundial quando reagrupados ou movidos entre camadas. A rotação e a escala da camada não são suportadas pelo MVR 1.6.

## Recursos e armazenamento de projetos

GDTFs, símbolos e modelos importados são retidos com recursos do projeto para que possam ser resolvidos após a economia e reabertura. Verifique os perfis e modos ausentes antes da exportação; ver [Download de GDTF](gdtf-download.md) e [Solução de problemas](troubleshooting.md).

Salve o trabalho em andamento como `.pstg`, que preserva o contexto do projeto Perastage, layouts e símbolos do projeto. MVR é o formato de intercâmbio. A Perastage armazena seus próprios metadados de troca em UserData, de propriedade de aplicativos, compatíveis com padrões; outros aplicativos podem não reter esses metadados.

Objetos FocusPoint importados com geometria direta mantêm suas identidades, transforma e lumina os links Focus através do projeto save/reopen e MVR export. As definições de classe padrão e os links de classificação em objetos suportados são retidos entre camadas, salva/reabertura do projeto, exportação e mesclagem de MVR, incluindo classes não utilizadas. Os nomes de classe são preservados; ainda não há controles de visibilidade de classe. As definições do MVR Symdef e as instâncias de símbolo aninhadas retêm nomes, UUIDs, referências compartilhadas e posicionamentos de geometria, incluindo definições não utilizadas. Dados do VideoScreen e do projetor, mídia baseada em arquivos e crianças de objetos paramétricos sobrevivem à exportação normal de PSTG save/reopen e MVR canônico, mesmo que não tenham editor. Texturas de modelo e outras dependências relativas viajam com seu modelo; o arquivo importado permanece inalterado. A edição da geometria de uma instância mantém sua definição original e dá à instância editada uma definição separada.

Os UUIDs de objeto importados repetidos são reparados por ocorrência, mantendo instâncias, posicionamentos e atribuições de classe separados. Campos GDTF opcionais vazios são normalizados. Uma vinculação opcional incompleta Truss/Support GDTF é omitida com um aviso, incluindo quaisquer atribuições de rede que dependem dele; geometria e endereços DMX permanecem. Revise o registro e exporte detalhes de aviso. O MVR importado nunca é substituído por essas operações.

As anomalias de importação recuperáveis são reparadas em uma cópia de exportação. Relacionamentos e recursos inválidos ou indisponíveis são omitidos apenas quando necessário, com avisos precisos nos detalhes de exportação de log e MVR. Um perfil de refletor necessário em falta pode usar um cubo provisório. Sua pegada DMX é desconhecida. A referência de origem, modo e endereços permanecem disponíveis. Verifique a fila de download para modos não resolvidos e escolha o perfil correto antes de usar o patch. Avisos e evidências de campo originais sobrevivem à reabertura; os bytes de ativos ausentes ainda exigem o pacote de origem original. Salvar nunca altera o MVR importado. Veja o [relatório de cobertura de integridade de dados](https://github.com/PeramatoG/Perastage/blob/main/docs/audits/mvr-1.6-data-integrity-and-roundtrip.md) para cobertura de intercâmbio verificada.

Os valores de FixtureID, FixtureIDNumérico e UnitNumber são válidos para presença, zero e duplicatas opcionais. Números inteiros válidos além da faixa numérica do editor são preservados como texto padrão sem renumeração implícita. As edições explícitas continuam a ser possíveis. Os campos de origem malformada são divulgados individualmente.

## Recuperação do projeto

Se um salvamento normal falhar, o Perastage tenta salvar seu trabalho atual em um separado `.recovery.pstg` arquivo e mostra seu caminho completo. O arquivo de projeto anterior permanece inalterado e a sessão de edição permanece não salva. Abra o arquivo mostrado na mensagem com **File → Open**, então use **Save As** para criar um projeto normal uma vez que o problema relatado é resolvido. Se um recurso referenciado já estiver faltando, encontre o arquivo original e restaure o link.

Se uma cena de relatórios de salvamento regular for reparada, reabra o projeto salvo para continuar editando com a cena reparada. O log de diagnósticos lista os reparos.

## Exportar MVR

1. Escolha **File → Export MVR...**.
2. Escolha um destino; o nome do arquivo sugerido usa o nome do projeto quando disponível.
3. Exportar e verificar o resultado no pedido de recebimento.

[Preferências](preferences.md#importação-e-exportação-mvr) oferece uma opção de compatibilidade com treliça-geometria. Os símbolos de projeto salvos no PSTG não são exportados para MVR ou GDTFs incorporados.

A exportação normal sempre usa MVR canônico, combinando `scene.mvr` salvo em PSTG para o mesmo estado de cena. Para criar um arquivo alternativo, ative **Use compatibility export for this file** na caixa de diálogo de exportação e escolha a representação. A preferência salva sugere essa escolha; não permite a exportação de compatibilidade automaticamente. Direct Geometry3D expande as referências de tress Symbol/Symdef sem alterar a cena do projeto ou seus identificadores.

Após a importação, você pode trabalhar na cena com o resumo aberto. Escolha **Detalhes** para ler os avisos de cada grupo. Erros graves interrompem a importação e preservam a cena anterior. Cancelar a fila GDTF mantém os perfis originais ou as alternativas existentes.
