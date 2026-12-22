import 'dart:io';
import 'package:flutter_test/flutter_test.dart';

import '../bin/skills.dart';

void main() {
  late Directory tempDir;
  late Uri skillsRoot;

  const expectedSkills = [
    'flutter-recorder-autogain',
    'flutter-recorder-echo-cancellation',
    'flutter-recorder-idioms',
    'flutter-recorder-recording',
    'flutter-recorder-setup',
    'flutter-recorder-silence-detection',
    'flutter-recorder-streaming',
    'flutter-recorder-visualization',
  ];

  setUp(() {
    tempDir = Directory.systemTemp.createTempSync('recorder_skills_test_');
    skillsRoot = Directory.current.uri.resolve('skills/');
  });

  tearDown(() {
    if (tempDir.existsSync()) {
      tempDir.deleteSync(recursive: true);
    }
  });

  group('Agent Skills installer', () {
    test('discovers all bundled skills and defaults to .agents home', () async {
      final plan = await planSkillInstall(
        projectRoot: tempDir,
        skillsRoot: skillsRoot,
      );

      expect(plan.action, SkillInstallAction.install);
      expect(plan.homes, ['.agents/skills']);
      expect(plan.skillNames.length, 8);
      expect(plan.installCount, 8);
      expect(plan.updateCount, 0);
      expect(plan.skillNames, contains('flutter-recorder-setup'));
      expect(plan.skillNames, contains('flutter-recorder-recording'));
      expect(plan.skillNames, contains('flutter-recorder-streaming'));
      expect(plan.skillNames, contains('flutter-recorder-silence-detection'));
      expect(plan.skillNames, contains('flutter-recorder-visualization'));
      expect(plan.skillNames, contains('flutter-recorder-autogain'));
      expect(plan.skillNames, contains('flutter-recorder-echo-cancellation'));
      expect(plan.skillNames, contains('flutter-recorder-idioms'));
    });

    test(
      'installs all skills into default .agents/skills and is idempotent',
      () async {
        final result = await installSkills(
          projectRoot: tempDir,
          skillsRoot: skillsRoot,
        );

        expect(
          result,
          contains(
            'Installed 8 flutter_recorder agent skills into .agents/skills.',
          ),
        );

        for (final skillName in expectedSkills) {
          final skillFile = File.fromUri(
            tempDir.uri.resolve('.agents/skills/$skillName/SKILL.md'),
          );
          expect(
            skillFile.existsSync(),
            isTrue,
            reason: '$skillName/SKILL.md should exist',
          );
        }

        // References should also be copied
        final webRef = File.fromUri(
          tempDir.uri.resolve(
            '.agents/skills/flutter-recorder-setup/references/web.md',
          ),
        );
        expect(webRef.existsSync(), isTrue);

        final permsRef = File.fromUri(
          tempDir.uri.resolve(
            '.agents/skills/flutter-recorder-setup/references/platform-permissions.md',
          ),
        );
        expect(permsRef.existsSync(), isTrue);

        // Subsequent plan should be upToDate
        final planAfter = await planSkillInstall(
          projectRoot: tempDir,
          skillsRoot: skillsRoot,
        );
        expect(planAfter.action, SkillInstallAction.upToDate);
        expect(planAfter.installCount, 0);
        expect(planAfter.updateCount, 0);
      },
    );

    test('installs into all present agent homes', () async {
      // Create .claude and .cursor directories in the project root
      Directory.fromUri(tempDir.uri.resolve('.claude/')).createSync();
      Directory.fromUri(tempDir.uri.resolve('.cursor/')).createSync();

      final plan = await planSkillInstall(
        projectRoot: tempDir,
        skillsRoot: skillsRoot,
      );

      expect(plan.homes, ['.claude/skills', '.cursor/skills']);

      await installSkills(projectRoot: tempDir, skillsRoot: skillsRoot);

      final claudeSkill = File.fromUri(
        tempDir.uri.resolve('.claude/skills/flutter-recorder-setup/SKILL.md'),
      );
      final cursorSkill = File.fromUri(
        tempDir.uri.resolve('.cursor/skills/flutter-recorder-setup/SKILL.md'),
      );
      expect(claudeSkill.existsSync(), isTrue);
      expect(cursorSkill.existsSync(), isTrue);

      // .agents should not be created when other agent homes exist
      final agentsDir = Directory.fromUri(tempDir.uri.resolve('.agents/'));
      expect(agentsDir.existsSync(), isFalse);
    });

    test('detects stale versions and updates them', () async {
      await installSkills(projectRoot: tempDir, skillsRoot: skillsRoot);

      // Modify one installed skill to have version: 0, whatever its own is.
      final file = File.fromUri(
        tempDir.uri.resolve('.agents/skills/flutter-recorder-idioms/SKILL.md'),
      );
      final content = file.readAsStringSync().replaceFirst(
        RegExp(r'^version: \d+$', multiLine: true),
        'version: 0',
      );
      file.writeAsStringSync(content);

      final plan = await planSkillInstall(
        projectRoot: tempDir,
        skillsRoot: skillsRoot,
      );

      expect(plan.action, SkillInstallAction.update);
      expect(plan.updateCount, 1);
      expect(
        describeSkillPlan(plan),
        contains(
          '1 flutter_recorder agent skill(s) have a newer version available',
        ),
      );

      // Re-installing updates it
      await installSkills(projectRoot: tempDir, skillsRoot: skillsRoot);

      final planAfter = await planSkillInstall(
        projectRoot: tempDir,
        skillsRoot: skillsRoot,
      );
      expect(planAfter.action, SkillInstallAction.upToDate);
    });

    test('CLI --check exit code reflects installation state', () async {
      final binScript = Directory.current.uri
          .resolve('bin/skills.dart')
          .toFilePath();

      final dartExe = Platform.executable.contains('flutter_tester')
          ? 'dart'
          : Platform.executable;
      // On Windows the `dart` of a Flutter SDK is dart.bat, which only a
      // shell can start.
      final runInShell = Platform.isWindows && dartExe == 'dart';

      // Check on uninstalled tempDir -> exit code 1
      final resultBefore = Process.runSync(dartExe, [
        binScript,
        '--check',
        '--project-root',
        tempDir.path,
      ], runInShell: runInShell);
      expect(resultBefore.exitCode, 1);
      expect(resultBefore.stdout.toString(), contains('are not installed'));

      // Run installation CLI
      final installResult = Process.runSync(dartExe, [
        binScript,
        '--project-root',
        tempDir.path,
      ], runInShell: runInShell);
      expect(installResult.exitCode, 0);
      expect(
        installResult.stdout.toString(),
        contains('Installed 8 flutter_recorder agent skills'),
      );

      // Check on installed tempDir -> exit code 0
      final resultAfter = Process.runSync(dartExe, [
        binScript,
        '--check',
        '--project-root',
        tempDir.path,
      ], runInShell: runInShell);
      expect(resultAfter.exitCode, 0);
      expect(
        resultAfter.stdout.toString(),
        contains(
          'The flutter_recorder agent skills are up to date (8 installed).',
        ),
      );
    });
  });
}
