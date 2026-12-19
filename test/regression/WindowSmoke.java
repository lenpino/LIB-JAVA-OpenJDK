public final class WindowSmoke {
    public static void main(final String[] args) {
        java.awt.EventQueue.invokeLater(new Runnable() {
            public void run() {
                final java.awt.Frame frame = "swing".equals(args[0])
                        ? new javax.swing.JFrame("F0 Swing")
                        : new java.awt.Frame("F0 AWT");
                frame.addWindowListener(new java.awt.event.WindowAdapter() {
                    public void windowClosing(java.awt.event.WindowEvent event) {
                        frame.dispose();
                    }
                });
                frame.add("swing".equals(args[0]) ? new javax.swing.JLabel("F0 window")
                                                : new java.awt.Label("F0 window"));
                frame.setSize(260, 120);
                frame.setVisible(true);
            }
        });
    }
}
