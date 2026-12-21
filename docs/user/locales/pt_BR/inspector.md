# MVR / GDTF Inspector

Abra **View → Layout Views → MVR / GDTF Inspector** para examinar o instantâneo do projeto atual. A inspeção é somente leitura: não modifica o projeto ou o arquivo inspecionado, altera a seleção do projeto ou marca o projeto como editado.

Passe o mouse sobre os botões de ação quadrados para ver seus nomes. Arraste qualquer divisor vertical para alocar mais espaço para a fonte XML ou visualização.

## Escolha o que inspecionar

- A visualização atual do projeto é um instantâneo, não uma cena de atualização contínua. Uso **Refresh** depois de editar para capturar o mais recente estado do projeto.
- Use **Open external...** para inspecionar um externo `.mvr` ou `.gdtf` sem importá-lo.

## Procurar conteúdo MVR e GDTF

Para MVR, navegue na árvore de pacotes para inspecionar entradas de arquivo ou use a árvore de cena para examinar objetos de cena e seus nomes, tipos e UUIDs. Ative um GDTF incorporado para abrir sua definição de refletor e, em seguida, retorne ao MVR pai.

Para GDTF, revise a identidade do FixtureType, informações físicas e revisões. Selecione um modo DMX para inspecionar seus canais, funções e conjuntos. Revise rodas, slots, filtros e referências de recursos nas páginas de detalhes.

## Fonte e visualização

Selecione um recurso de pacote para examinar sua origem ou visualização. XML e texto simples aparecem em **Source**; SVG oferece XML e uma visualização renderizada. Imagens suportadas e modelos GLB/3DS aparecem em **Preview**. Recursos não suportados ou superdimensionados permanecem listados com um status de visualização.

Use a pesquisa de origem, dobra e controles de cópia para examinar XML. Documentos grandes podem começar com uma visualização limitada e oferecer uma ação explícita para carregar o texto completo. Arraste os divisores de painel para dar navegação, origem, detalhes ou visualizar mais espaço.

## Questões e diagnósticos

**Issues** grupos relataram problemas; **Diagnostics** fornece mais detalhes para investigação. Uma limitação de visualização por si só não significa que o arquivo é inválido. O Inspetor não repara pacotes nem baixa recursos ausentes. Use os fluxos de trabalho de edição normais para correções, ou [exportar um relatório de diagnóstico](troubleshooting.md#registros-e-relatórios-de-diagnóstico) ao relatar um problema.

## Potência dos refletores para planejamento

A potência do refletor é o consumo máximo de entrada usado para o planejamento. Um valor ausente é mostrado como **—** no editor e tabela do refletor; um zero explicitamente declarado permanece zero. O poder do feixe é informativo e nunca substitui a falta de energia de entrada. A visão geral do GDTF mostra a fonte elétrica e o total informativo do feixe. Questões de Revisão/Diagnóstico para entradas ambíguas, declarações conflitantes ou totais de feixe acima da entrada declarada.

O poder de edição no editor ou tabela de refletor normal cria uma correção de projeto para esse dispositivo. Os cálculos usam-no imediatamente e salvar o PSTG preserva-o sem alterar o arquivo de origem. Outros casos mantêm seus próprios valores. As correções explícitas de documentos GDTF exigem um campo elétrico seguro existente; o Perastage preserva as informações do conector e registra uma Revisão padrão. Se não houver um campo seguro, mantenha a correção no projeto em vez de inventar um conector ou topologia de entrada de energia. As substituições de energia do projeto não são automaticamente escritas em GDTFs durante a exportação de MVR.

## Pré-visualizações no editor de refletores

No Editor de Refletores, o Preview começa com **All fixture**. Selecione uma Geometria para inspecionar sua subárvore no modo Solo; instâncias repetidas do Modelo permanecem escolhas separadas. A miniatura GDTF abaixo dele suporta raiz canônica PNG e SVG.

Em Símbolos, selecione a **Standard GDTF** Modelo para ver seus recursos exatos de Top/Front/Side, dimensões e PrimitiveType. Dicas de ferramentas mostram caminhos, deslocamentos de inserção e diagnósticos. Um recurso presente pode ter uma visualização não suportada. O independente **Perastage project (PSTG)** grupo mostra o luminário-lar Top/Front/Side/Bottom, com procedência distinta para substituições de usuários. A abertura dessas prévias e a geração de símbolos de projeto preservam os recursos do GDTF de autoria.
