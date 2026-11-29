export const SITE_CONFIG = {
  name: 'MFDM - Drum Machine',
  shortName: 'MFDM',
  version: 'v1.0.0',
  subtitle: '10-Voice Hybrid Analog Drum Machine & Polyrhythmic Sequencer for macOS',
  description:
    'MFDM - Drum Machine is a free 10-voice hybrid analog drum synthesizer and 32-step polyrhythmic sequencer for macOS in Standalone (Ableton Link), VST3, and Audio Unit (AU) formats.',
  repoUrl: 'https://github.com/mauro-titanio/mfdm-drum-machine',
  // Configurable release download URL (override with PUBLIC_DOWNLOAD_URL in Vercel/GitHub Pages)
  downloadUrl:
    import.meta.env.PUBLIC_DOWNLOAD_URL ||
    'https://github.com/mauro-titanio/mfdm-drum-machine/releases/download/v1.0.0/MFDM-Drum-Machine-macOS-v1.0.0.zip',
  quickInstallCmd:
    'curl -fsSL https://raw.githubusercontent.com/mauro-titanio/mfdm-drum-machine/main/install.sh | bash',
  archiveName: 'MFDM-Drum-Machine-macOS-v1.0.0.zip',
  license: 'MIT License',
} as const;
