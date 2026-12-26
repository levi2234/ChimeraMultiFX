import { render } from 'preact';
import { AppController } from './AppController.jsx';
import { ConfirmDialogProvider } from './components/ConfirmDialog.jsx';
import './styles.css';

console.info('Chimera UI build 2026-07-16 recovery');
render(<ConfirmDialogProvider><AppController /></ConfirmDialogProvider>, document.querySelector('#app'));
