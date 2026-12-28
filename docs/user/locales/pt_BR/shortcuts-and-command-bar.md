# Atalhos e barra de comandos

Esta página de referência consolida os fluxos de trabalho de teclado, mouse e barra de comando mais práticos da ajuda do aplicativo para que você possa trabalhar mais rápido sem sair do shell docs.

## Edição da cena

- `Ctrl+X`: corte os refletores, treliças, suportes e objetos de cena selecionados.
- `Ctrl+C`: copiar os elementos de cena selecionados.
- `Ctrl+V`: cole elementos de cena copiados no projeto atual.

Esses comandos suportam seleções mistas e também estão disponíveis no **Edit** menu. Quando um campo de texto ou célula de tabela está sendo editado, as mesmas chaves mantêm seu comportamento de edição de texto nativo.

## Atalhos globais

| Atalho | Ação |
| --- | --- |
| `Ctrl+N` | Novo projeto |
| `Ctrl+L` | Carregar projeto |
| `Ctrl+S` | Salvar projeto |
| `Ctrl+Q` | Fechar aplicativo |
| `Ctrl+Z / Ctrl+Y` | Desfazer / Refazer |
| `Del` | Excluir seleção |
| `Ctrl+G` | Agrupe a seleção transversal ativa |
| `Ctrl+U` | Desgrupos de objetos selecionados do seu grupo direto |
| `F1` | Ajuda aberta |
| `Ctrl+Alt+D` / `Ctrl+Shift+D` | Distribuir refletores em treliça / entre pontos |
| `P` / `R` | Console de foco e pré-preenchimento `pos ` / `rot ` widgets editáveis externos |
| `F` | Console de foco e pré-preenchimento `fixture ` (widgets editáveis externos) |
| `1 / 2 / 3 / 4` | Mude para Luminárias / Treliças / Suportes / Objetos |

## Atalhos do visualizador

| Atalho | Ação |
| --- | --- |
| `Z` | Visualização de ajuste (visor 2D/3D focado) |
| `NumPad1` | Vista frontal |
| `NumPad3` | Vista lateral/direita |
| `NumPad7` | Vista superior |
| `NumPad5` | Redefinir orientação da câmera 3D |
| `Arrow keys` (3D) | Câmera de órbita |
| `Shift + Arrow keys` (3D) | Pan câmera |
| `Alt + Arrow keys` (2D/3D) | Zoom dentro/saída |
| `Arrow keys` (2D) | Vista panorâmica |

## Atalhos da vista Layout

| Atalho | Ação |
| --- | --- |
| `Delete` | Excluir elemento de layout selecionado |
| `Z` | Visualização de layout de ajuste |

## Atalhos de entrada do console

| Atalho | Ação |
| --- | --- |
| `Esc` | Aviso de saída e reative os atalhos do aplicativo |
| `Up / Down` | Navegue pelo histórico de comandos |
| `Home` | Mover para o início da entrada (após o prompt) |
| `Left / Backspace` | Não pode mover-se antes do prompt |

## Atalhos do mouse (3D visualizador)

| Ação | Resultado |
| --- | --- |
| Arrasto esquerdo | Câmera de órbita |
| Shift + arrasto esquerdo ou arrasto do meio | Pan câmera |
| Roda do mouse | Zoom dentro/saída |
| Clique esquerdo | Selecione fixture/truss/object sob o cursor |
| Shift/Ctrl + clique esquerdo | Seleção de alternância |
| Ctrl + arrasto esquerdo | Retângulo select |
| Etiqueta de refletor de clique duplo | Abrir caixa de diálogo de patch de refletor |

## Uso rápido da barra de comandos

1. Concentre a barra de comando.
2. Fora widgets editáveis, use `P`, `R`, ou `F` para focar e preencher o Console.
3. Editar o texto do comando.
4. Execute e verifique o resultado em tabelas/visualizadores.
5. Reutilizar histórico de comandos para alterações repetitivas.

## CLI experimental

Começando com 1.7.0, Perastage inclui um experimental `perastage-cli` para automação e fluxos de trabalho avançados. Execute-o em um terminal:

| Plataforma | Exemplo |
| --- | --- |
| Windows (PowerShell, instalação padrão) | `& "C:\Program Files\Perastage\perastage-cli.exe" --help` |
| macOS (app instalado em aplicativos) | `/Applications/Perastage.app/Contents/MacOS/perastage-cli --help` |
| Linux AppImage (substitua o nome do arquivo pelo seu download) | `./Perastage-1.7.0-x86_64.AppImage --cli --help` |
| Arch Linux | `perastage-cli --help` |

Use `--version` para verificar a versão instalada. Windows e macOS não adicionam a CLI ao PATH. Comandos e opções permanecem em inglês. `inspect` lê os arquivos sem alterá-los; `scene` requer um arquivo de saída separado e nunca sobrescreve sua fonte; `live` conecta-se apenas a uma instância local em execução do Perastage sobre o loopback. Experimental refere-se à maturidade de suporte e estabilidade; as regras de validação e atomicidade existentes ainda se aplicam. A versão independente inclui o adaptador MCP. Para gramática detalhada, veja [Desenvolvedor CLI](https://github.com/PeramatoG/Perastage/blob/main/docs/developer/cli.md).

## MCP

**Acesso local CLI/MCP experimental**

Em Preferências → Interface → Controle externo, teste a instalação e copie a configuração para um cliente local confiável. Ative o acesso local, clique em **Autorizar agora** e teste a leitura com `live_scene_summary`. Se a porta 49155 estiver ocupada, verifique outras instâncias.

O acesso começa desativado. A autorização inicial permite apenas leitura. Alterar permissões revoga o acesso imediatamente. Autorize separadamente a edição da cena e o GDTF Share. Importar ou substituir dispositivos exige ambas as permissões. Autorize o cliente novamente.

Revogue o acesso após o uso. Desmarcar o acesso local interrompe o serviço imediatamente, mesmo se cancelar as preferências. Autorize novamente após trocar de projeto ou reiniciar. Fechar o chat não revoga o acesso. A configuração contém o caminho do arquivo privado. Outros programas da mesma conta podem lê-lo. Não compartilhe o conteúdo.

Identifique a cena aberta com `live_build_context`. Escolha os GDTFs locais com `live_build_assets`, confira o modo e visualize os equipamentos ou trechos de treliça antes de criá-los. Você também pode adicionar tubos e telas de vídeo, organizar os objetos e atribuir endereços DMX separadamente. Atualize o contexto após cada edição. Cada lote de alterações pode ser desfeito em uma etapa.

Escolha Codex (config.toml), Claude Desktop, VS Code, LM Studio ou JSON genérico. Copie a configuração para o arquivo indicado e reinicie o cliente local. Você pode copiar com o acesso desativado.

<!-- PERASTAGE_CONSOLE_HELP_BEGIN -->

## Comandos de console (freqüentes e úteis)

### Comandos de seleção

| Comando | Descrição |
| --- | --- |
| `clear` | Limpar luminárias, treliças e seleções de objetos |
| `f ...` | Selecione refletores por ID |
| `t ...` | Selecione treliças por número de unidade (limpa a seleção de treliças primeiro) |

Exemplos de sintaxe de seleção:

- Única identificação: `f 12`
- Escala: `f 1-5`, `f 1 thru 5`, `f 1 t 5`
- Adicionar/remover: `f + 10 - 3`
- Misturado: `f 1 3 5 7-9`

### Comandos de posição e rotação

| Comando | Descrição |
| --- | --- |
| `pos x <values>` | Definir posições X |
| `pos y <values>` | Definir posições Y |
| `pos z <values>` | Definir posições Z |
| `pos <x>,<y>,<z>` | Coloque X/Y/Z juntos |
| `x <values>` / `y <values>` / `z <values>` | Atalhos do eixo para `pos` |
| `rot x <values>` / `rot y <values>` / `rot z <values>` | Conjunto de rolo/arremesso/gaisa |
| `rot x\|y\|z <values> --group` ou `--g` | Gire a seleção completa como um grupo |

Notas:

- Os valores de posição do console e as coordenadas dinâmicas usam medidores; valores de rotação usam graus.
- Um valor se aplica a todos os itens selecionados.
- Dois valores distribuem linearmente do início ao fim através da seleção; `t` e `thru` são aceitos como separadores de alcance opcionais, assim `pos x -7 t 7`, `pos x -7 thru 7`, e `pos x -7 7` são equivalentes.
- Use `++` / `--` para compensações relativas. Valores compactos e espaçados são ambos aceitos, por exemplo `pos x ++1.5`, `pos x ++ 1.5`, `pos z --1`, e `pos z -- 1`.
- Segue-se movimento agrupado [Seleção & Preferências de movimento](preferences.md#seleção-e-movimento).
- Pivô de rotação de grupo padrão para seleção de central de caixa delimitadora.
- Você pode substituir o pivô com um trailing `x,y,z` trigêmeo, por exemplo `rot y ++45 --g -2.5,0,0`.

### Sistemas de referência das transformações

Machados do mundo são o padrão para transformações de barra de comando. Os comandos de posição e rotação relativos podem optar por eixos locais com `--local` ou `-l`:

```text
f 1
pos x ++ 1
pos x ++ 1 --local
rot y ++ 45
rot y ++ 45 -l
rot z ++ 30 --group --local
```

Modificadores de espaço de transformação afetam operações incrementais (`++` e `--`). Posições absolutas usam coordenadas do mundo. Rotações absolutas editam os ângulos mundiais de Euler em graus usando Rz × Ry × Rx. X é Roll, Y é Pitch e Z é Yaw. Ângulos positivos seguem a regra da direita, então +90 ° em torno de Z gira + X em direção +Y. Os projetos existentes mantêm a sua orientação física. Ângulos exibidos podem mudar e scripts usando valores de rotação anteriores podem precisar de atualização. O **Local Axes** botão da barra de ferramentas é persistente e afeta a janela de visualização transforma apenas. Histórico de barra de comando e scripts são executados independentemente desse estado da barra de ferramentas.

<!-- PERASTAGE_CONSOLE_HELP_END -->

## Foco e comportamento prioritário

- Os atalhos são bloqueados durante a digitação em campos/células de texto editáveis.
- Os atalhos do visualizador são executados no visualizador atualmente focado.
- Os atalhos de diálogo-local permanecem locais para essa caixa de diálogo.

## Criar a partir de atalhos locais de diálogo de texto

| Atalho | Ação |
| --- | --- |
| `↑` / `↓` | Mova-se através de sugestões |
| `Enter` ou `Tab` | Aceitar sugestão selecionada |
| `Esc` | Feche sugestões sem fechar diálogo |

Para controles de edição de página e layout do mouse, consulte [Layouts e PDF](layouts.md).
