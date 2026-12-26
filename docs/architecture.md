<!-- SPDX-FileCopyrightText: 2026 KSTM Modern contributors -->
<!-- SPDX-License-Identifier: GPL-3.0-or-later -->

# Arquitetura

## Visão geral

O KSTM Modern separa o núcleo testável (sem dependência de UI) da camada de
interface:

```text
src/domain/   Profile, Tunnel, ConnectionState, validação
src/ssh/      buildSshCommand, SshProcess, QProcessSshProcess,
              Scheduler, ConnectionController, ProfileManager
src/config/   ProfileStore (JSON v1), LegacyImporter (KSTM/gSTM)
src/app/      AutostartManager, main.cpp (CLI, D-Bus, KConfig)
src/ui/       MainWindow, ProfileDialog, TunnelDialog, stateutils
```

`kstm-core` contém domínio, SSH e configuração e depende apenas de Qt Core e
Qt Network. `kstm-ui` adiciona Qt Widgets e KDE Frameworks 6
(`KConfigCore`, `KCoreAddons`, `KDBusAddons`, `KI18n`, `KNotifications`,
`KStatusNotifierItem`, `KWidgetsAddons`). O executável `kstm` apenas monta as
dependências e inicia o aplicativo.

## Domínio

- `Tunnel`: `id`, `name`, `type` (`local`, `remote`, `dynamic`), `bindAddress`,
  `listenPort`, `remoteHost`, `remotePort`, `enabled`.
- `Profile`: `id`, `name`, `host`, `port` (0 = padrão do SSH), `user`,
  `identityFile`, `askpass`, `acceptNewHostKeys`, `autoConnect`, `autoRestart`,
  `maxRestarts` e lista de túneis.
- `validateProfile`/`validateTunnel` impedem nomes vazios, hosts inválidos,
  opções disfarçadas de valores (`-...`), portas fora de 1–65535, bind vazio,
  túneis habilitados sem porta de escuta etc. Lista vazia de túneis gera aviso
  (não erro) e `0.0.0.0`/`*` em bind gera aviso de exposição.

## Comando SSH

`buildSshCommand(profile, askpassPath)` retorna programa + argumentos + ambiente:

```text
ssh -N -T \
    -o ExitOnForwardFailure=yes \
    -o ConnectTimeout=10 \
    -o ServerAliveInterval=30 \
    -o ServerAliveCountMax=3 \
    [-o StrictHostKeyChecking=accept-new] \
    [-o NumberOfPasswordPrompts=1 | -o BatchMode=yes] \
    [-p porta] [-l usuário] [-i identidade] \
    -L bind:porta:destino:porta ... \
    -R bind:porta:destino:porta ... \
    -D bind:porta ... \
    host
```

- `SSH_ASKPASS` e `SSH_ASKPASS_REQUIRE=force` são definidos somente quando o
  perfil permite askpass e um executável `ksshaskpass` foi encontrado. Nesse
  caso usa-se `NumberOfPasswordPrompts=1`; caso contrário usa-se
  `BatchMode=yes`.
- Hosts IPv6 são formatados como `[endereço]`.
- O destino é sempre o último argumento.
- Nunca é adicionado `-g`.

## Supervisão de processos

`SshProcess` é a interface abstrata de processo; `QProcessSshProcess` usa
`QProcess` com stdin nulo e canais separados, encaminha stderr incrementalmente
e define `PR_SET_PDEATHSIG=SIGTERM` no Linux. Um `Scheduler` injetável
(`QtScheduler` em produção, `FakeScheduler` nos testes) agenda timeouts e
reconexões.

`ConnectionController` implementa a máquina de estados:

```text
Disconnected --start--> Connecting --started--> Connected
Connected/Connecting --saída inesperada--> Restarting --timer--> Connecting
qualquer estado ativo --disconnect--> Stopping --finished--> Disconnected
falha definitiva / failedToStart --> Error
```

- `autoRestart` tenta até `maxRestarts` com atraso exponencial a partir de
  `baseRestartDelayMs` (1000 ms), limitado a `maxRestartDelayMs` (60000 ms).
- `failure` é emitido apenas ao entrar em `Error` definitivo.
- `disconnect()` durante `Restarting` cancela o timer; durante `Stopping`
  agenda `kill()` após `stopTimeoutMs` (5000 ms).
- `start()` manual zera o contador de tentativas; `failedToStart` não tenta
  reconectar.
- O destrutor encerra e mata o processo para não deixar túneis órfãos.

`ProfileManager` mantém o catálogo de perfis, cria um `ConnectionController`
por perfil sob demanda, bloqueia edição/remoção de perfis ativos, persiste
mudanças via `ProfileStore` e propaga sinais com o ID do perfil.

## Persistência e importação

- `ProfileStore` lê/grava JSON com `"version": 1` e array `"profiles"`.
  Campos ausentes usam padrões; IDs ausentes recebem UUID v4. Arquivos
  inexistentes carregam como lista vazia. Versão desconhecida ou JSON inválido
  retornam erro. A gravação usa `QSaveFile` e permissão `0600`.
- `LegacyImporter` reconhece XML do KSTM e arquivos `.gstm` do gSTM. Para o
  KSTM, `allowRemote=true` em túnel local vira bind `0.0.0.0`. Para o gSTM,
  `preset=1` limpa porta/usuário/identidade e usa o host como alias SSH;
  `maxrestarts` ausente vira 3.
- Importações via `ProfileManager::importProfiles` geram novos IDs e renomeiam
  duplicados com sufixo ` (2)`, ` (3)`...

## Interface e ciclo de vida

- `MainWindow` usa `KStatusNotifierItem` para bandeja e menu de contexto com
  ações por perfil, `KNotification` para falhas e `KSharedConfig` para
  preferências (`CloseToTray`, `ShowNotifications`, `Geometry`).
- Fechar a janela esconde na bandeja quando `CloseToTray` está ativo. "Sair"
  marca `m_quitting`, salva geometria, chama `ProfileManager::shutdown()` e
  encerra o loop de eventos.
- `main.cpp` cria `KDBusService(Unique | NoExitOnFailure)`, processa opções de
  CLI e entrega novas invocações à instância existente. `--minimized` mantém a
  janela oculta; sem ele a janela é exibida.
- `AutostartManager` grava/remove o desktop file de autostart com
  `Exec=<caminho> --minimized`.
