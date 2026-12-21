// Ponto de entrada do helper de Windows e Linux, dentro do pacote fixado no lockfile.
import 'dart:io';

import 'package:flutter/widgets.dart';
import 'package:voges_updater/voges_updater.dart';

Future<void> main(List<String> arguments) async {
  final code = Platform.environment['VOGES_CLICK_LANGUAGE'];
  final locale = const ['en', 'pt', 'es'].contains(code) ? Locale(code!) : null;
  if (Platform.isWindows) {
    // O editor já iniciou a cópia temporária. O launcher ignora cópias recentes.
    final launcher = WindowsUpdaterLauncher(
      app: vogesClick,
      executable: Platform.resolvedExecutable,
    );
    try {
      await launcher.cleanUp();
    } on FileSystemException {
      // Um arquivo temporário ocupado não impede uma atualização.
    } on StateError {
      // Sem LOCALAPPDATA, a sessão informa a falha e oferece reabrir o editor.
    }
    return runUpdater(arguments: arguments, host: vogesClick, locale: locale);
  }
  if (!Platform.isLinux) exit(64);
  // A origem do pedido é o helper instalado. O catálogo da suíte continua
  // apontando para o editor ao procurar processos e reabrir o Click.
  final host = SuiteApp(
    name: vogesClick.name,
    repository: vogesClick.repository,
    downloadPage: vogesClick.downloadPage,
    macos: vogesClick.macos,
    windows: vogesClick.windows,
    linux: LinuxTarget(
      package: vogesClick.linux.package,
      binary: '/usr/lib/voges-click/updater/voges_updater',
      launcher: vogesClick.linux.launcher,
      asset: vogesClick.linux.asset,
    ),
  );
  await runUpdater(arguments: arguments, host: host, locale: locale);
}
