<!-- SPDX-FileCopyrightText: 2026 KSTM Modern contributors -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# KSTM Modern

![CI](https://github.com/kstm-modern/kstm-modern/actions/workflows/ci.yml/badge.svg)

Gerenciador de túneis SSH para KDE, escrito em C++20 com Qt 6 Widgets e KDE
Frameworks 6. Tem como alvo o **KDE Plasma 6.7.5 ou superior** e não é específico
de uma distribuição Linux. É uma reescrita moderna inspirada no KSTM original e
no gSTM, usando o cliente `ssh` do sistema (OpenSSH) para toda a conexão.

## Recursos

- Perfis de conexão com túneis locais (`-L`), remotos (`-R`) e dinâmicos
  SOCKS5 (`-D`).
- Bind padrão em `127.0.0.1`; nunca adiciona `-g` implicitamente.
- Processo `ssh` executado com `-N -T`, `ExitOnForwardFailure=yes`,
  `ConnectTimeout=10`, keepalive (`ServerAliveInterval=30`,
  `ServerAliveCountMax=3`).
- Supervisão com máquina de estados
  (`Disconnected`, `Connecting`, `Connected`, `Restarting`, `Stopping`,
  `Error`), stderr capturado no log e reconexão automática com backoff
  exponencial (1 s até 60 s, limite configurável por perfil).
- Encerramento gracioso com `SIGTERM` e `SIGKILL` após timeout; no Linux os
  processos filhos recebem `PR_SET_PDEATHSIG` para evitar processos órfãos.
- **Nenhuma senha é armazenada.** A autenticação usa chaves, `ssh-agent`,
  `~/.ssh/config` e, opcionalmente, `ksshaskpass` via `SSH_ASKPASS`.
- Perfis em JSON versionado (`schema v1`) em
  `~/.config/kstm-modern/profiles.json`, com escrita atômica (`QSaveFile`) e
  permissão `0600`.
- Importação de configurações legadas do KSTM (`*.xml`/`*.gstm`) e do gSTM
  (`~/.config/gSTM/*.gstm`).
- Janela principal com lista de perfis, detalhes, túneis, preview do comando
  SSH e log; editor de perfis e de túneis com validação.
- Bandeja do sistema (`KStatusNotifierItem`), notificações
  (`KNotification`), instância única via `KDBusService`, fechar a janela
  esconde na bandeja e "Sair" encerra todos os túneis.
- CLI: `--connect <perfil>`, `--disconnect <perfil>`, `--minimized`.
- Preferências via KConfig (`~/.config/kstmrc`) e autostart
  (`~/.config/autostart/<app-id>.desktop`).
- Interface traduzida para português do Brasil (`pt_BR`).
- Licença GPL-3.0-or-later, REUSE compliance e créditos aos autores
  originais.

## Segurança

- O `ssh` é sempre iniciado por lista de argumentos (`QProcess`), sem shell e
  sem interpolação de comandos.
- Hosts, usuários, portas, nomes e destinos são validados antes de gerar o
  comando; valores iniciados por `-` são rejeitados.
- O padrão do OpenSSH para chaves de host é mantido. `StrictHostKeyChecking=accept-new`
  é opt-in por perfil; chaves de host alteradas continuam sendo rejeitadas.
- Sem `ksshaskpass` disponível (ou com a opção desligada no perfil), o comando
  usa `BatchMode=yes`, evitando prompts interativos travados.
- O arquivo de perfis não contém senhas nem chaves privadas; caminhos de
  chaves são apenas referências para o OpenSSH.
- A pipeline de segurança (`.github/workflows/security.yml`) executa:
  - **CodeQL** com as consultas `security-extended`;
  - **clang-tidy**, **cppcheck** e **flawfinder** para análise estática;
  - **Trivy** para segredos, misconfigurações e vulnerabilidades no
    repositório, e **Grype** para vulnerabilidades conhecidas nas dependências
    de runtime (pacotes RPM);
  - **Dependency Review** em pull requests e **Dependabot** para manter as
    GitHub Actions atualizadas.
  Os resultados SARIF são enviados ao GitHub code scanning.
- Veja [`SECURITY.md`](SECURITY.md) para o modelo de ameaças e como relatar
  vulnerabilidades.

## Requisitos e compilação

Requer **KDE Plasma 6.7.5 ou superior**, com Qt 6 Widgets, KDE Frameworks 6
(`KConfigCore`, `KCoreAddons`, `KDBusAddons`, `KI18n`, `KNotifications`,
`KStatusNotifierItem`, `KWidgetsAddons`), OpenSSH client e D-Bus. Qualquer
distribuição Linux que forneça essas bibliotecas pode compilar e executar o
aplicativo.

Dependências de build: CMake 3.24+, Ninja, compilador C++20, Gettext, Qt 6
Base, os módulos KDE Frameworks 6 listados acima e OpenSSH client. Para os
testes de integração são necessários também `sshd` e `ssh-keygen`.

Exemplo de instalação em sistemas baseados em Fedora (é o ambiente usado no
container de CI; use os pacotes equivalentes da sua distribuição):

```bash
sudo dnf install cmake ninja-build gcc-c++ gettext \
  qt6-qtbase-devel \
  kf6-kconfig-devel kf6-kcoreaddons-devel kf6-kdbusaddons-devel \
  kf6-ki18n-devel kf6-knotifications-devel \
  kf6-kstatusnotifieritem-devel kf6-kwidgetsaddons-devel \
  openssh-clients openssh-server \
  desktop-file-utils appstream reuse clang-tools-extra
```

Compilar e testar:

```bash
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Para executar:

```bash
./build/debug/kstm
```

O build de release usa `cmake --preset release` e `cmake --build --preset release`.
O preset `sanitize` habilita AddressSanitizer e UndefinedBehaviorSanitizer.

## Uso

### Interface gráfica

1. Crie um perfil em **Arquivo → Novo perfil...** ou importe um arquivo legado.
2. Informe host, porta e usuário (deixe vazio para usar `~/.ssh/config`).
3. Adicione túneis na aba **Túneis**; o tipo pode ser Local (`-L`), Remoto
   (`-R`) ou SOCKS (`-D`).
4. Conecte pelo botão da barra de ferramentas, pelo menu ou pela bandeja.
5. Feche a janela para manter os túneis em execução na bandeja. Use
   **Arquivo → Sair** para encerrar o aplicativo e todos os túneis.

### Linha de comando

```bash
kstm                            # abre a janela
kstm --minimized                # inicia oculto na bandeja
kstm --connect "Servidor"       # conecta o perfil pelo nome
kstm --disconnect "Servidor"    # desconecta o perfil pelo nome
kstm --connect "Servidor" --minimized
```

Se o KSTM Modern já estiver em execução, uma nova chamada é entregue à
instância existente via D-Bus (`KDBusService::Unique`). O nome do perfil pode
ser o nome exibido (sem diferenciar maiúsculas/minúsculas) ou o ID do perfil.

### Importação

- **Arquivo → Importar configuração legada...** aceita arquivos XML do KSTM e
  arquivos `*.gstm` do gSTM.
- **Arquivo → Importar pasta do gSTM...** importa todos os `*.gstm` de uma
  pasta, com `~/.config/gSTM` como sugestão inicial.

Perfis importados com nome duplicado são renomeados automaticamente
(`Nome (2)`, `Nome (3)`...) e recebem novos IDs. Túneis desabilitados são
preservados como desabilitados, e o bind explícito do arquivo legado é mantido.

## Formato dos perfis

Arquivo: `~/.config/kstm-modern/profiles.json` (permissão `0600`).

```json
{
  "version": 1,
  "profiles": [
    {
      "id": "9d6f0a4c-0d5e-4f1f-9a7e-2f3d4c5b6a71",
      "name": "Servidor de produção",
      "host": "prod.example.com",
      "port": 22,
      "user": "alice",
      "identityFile": "~/.ssh/id_ed25519",
      "askpass": true,
      "acceptNewHostKeys": false,
      "autoConnect": false,
      "autoRestart": true,
      "maxRestarts": 3,
      "tunnels": [
        {
          "id": "fe4d3b2a-1111-4222-8333-944455556666",
          "name": "PostgreSQL local",
          "type": "local",
          "bindAddress": "127.0.0.1",
          "listenPort": 15432,
          "remoteHost": "localhost",
          "remotePort": 5432,
          "enabled": true
        }
      ]
    }
  ]
}
```

Tipos de túnel: `local`, `remote` e `dynamic`. A documentação detalhada do
esquema e do comando SSH gerado está em
[`docs/architecture.md`](docs/architecture.md).

## Empacotamento

- **RPM:** `packaging/kstm-modern.spec`, spec de referência para sistemas
  baseados em RPM (como Fedora). Gere o tarball de fontes localmente com
  `git archive` e use `rpmbuild -ba packaging/kstm-modern.spec`; os assets de
  release publicam apenas os binários empacotados.
- **Flatpak:** `packaging/flatpak/io.github.kstm.Kstm.yaml`, para uso com
  `flatpak-builder` e o runtime `org.kde.Platform//6.12`.
- **App ID configurável:** o padrão é `io.github.kstm.Kstm`; pode ser
  alterado em tempo de configuração com `-DKSTM_APP_ID=seu.id.App`. Os nomes do
  desktop file, metainfo, ícone instalado, autostart e serviço D-Bus seguem
  esse valor.
- **Metadados:** desktop entry em `data/kstm.desktop.in`, AppStream em
  `data/kstm.metainfo.xml.in` e ícone SVG em `icons/kstm.svg`.

## Testes

- `tests/unit/`: QTest para domínio/validação, command builder, armazenamento
  JSON, importadores KSTM/gSTM, `ConnectionController` (processo e scheduler
  falsos), `ProfileManager`, autostart e diálogos da UI.
- `tests/integration/test_sshd_integration.cpp`: sobe um `sshd` local
  temporário na porta 127.0.0.1 com chave descartável e valida túneis reais
  `-L`, `-R` e `-D` (incluindo handshake SOCKS5), além do encerramento do
  processo ao desconectar. Requer `sshd` e `ssh-keygen`; é habilitado com
  `-DKSTM_BUILD_INTEGRATION_TESTS=ON` (ativo no preset `debug`).
- CI no GitHub Actions em container `fedora:44` (usado apenas como ambiente de
  build reproduzível, sem restringir a distribuição): build, testes unitários e
  de integração, validação de desktop/AppStream, `clang-format`, `reuse lint` e
  verificações de segurança.
- Release publica somente o binário empacotado (`.tar.gz`), o RPM e o bundle
  Flatpak.

## Estrutura do projeto

```text
src/
  app/        entrada do aplicativo, CLI, autostart
  config/     ProfileStore (JSON v1) e importadores legados
  domain/     Profile, Tunnel, validação e estados
  ssh/        command builder, processo, scheduler, controller e manager
  ui/         janela principal, diálogos, bandeja e notificações
data/         templates de desktop entry e AppStream
icons/        ícone SVG
po/           traduções (pt_BR)
tests/        testes unitários e de integração com sshd
packaging/    spec RPM e manifesto Flatpak
scripts/      scripts auxiliares de build e varredura de segurança
docs/         arquitetura e detalhes técnicos
```

## Créditos e licença

KSTM Modern é software livre licenciado sob **GPL-3.0-or-later**. Consulte
[`LICENSE`](LICENSE).

Inspirado e baseado nas ideias dos projetos originais:

- **KSTM** — Copyright (C) 2009 Adrià Julià i Juanola.
- **gSTM (Gnome SSH Tunnel Manager)** — Mark Smulders, John Spray, Dallen
  Wilson e colaboradores.

Esta é uma implementação nova; nenhum código-fonte dos projetos legados foi
copiado. Os créditos são mantidos no diálogo "Sobre" e nos documentos do
projeto.
