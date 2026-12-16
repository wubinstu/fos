const vscode = require('vscode');

function activate(context) {
    const item = vscode.window.createStatusBarItem(
        vscode.StatusBarAlignment.Left,
        100
    );
    item.text = '$(bug) FOS: Launch';
    item.tooltip = 'Start FOS QEMU + GDB debugging';
    item.command = 'fos.debug.start';
    item.show();

    const command = vscode.commands.registerCommand(
        'fos.debug.start',
        async () => {
            const folder = vscode.workspace.workspaceFolders?.[0];
            if (!folder) {
                vscode.window.showErrorMessage('Open the FOS workspace first.');
                return;
            }

            await vscode.debug.startDebugging(
                folder,
                'FOS: QEMU + GDB'
            );
        }
    );

    context.subscriptions.push(item, command);
}

function deactivate() {}

module.exports = {
    activate,
    deactivate,
};
