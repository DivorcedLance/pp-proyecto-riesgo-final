import type { Metadata } from "next";
import "./globals.css";
import { ConvexClientProvider } from "@/components/ConvexClientProvider";
import { ThemeProvider } from "@/components/ThemeProvider";
import { ThemeToggle } from "@/components/ThemeToggle";
import Link from "next/link";

export const metadata: Metadata = {
  title: "ParqueRiego - Edge AI Cono Sur",
  description: "Sistema de riego inteligente para parques urbanos",
};

export default function RootLayout({
  children,
}: {
  children: React.ReactNode;
}) {
  return (
    <html lang="es" className="dark" suppressHydrationWarning>
      <body>
        <ThemeProvider>
          <ConvexClientProvider>
            <nav className="border-b border-border bg-card sticky top-0 z-50">
              <div className="max-w-7xl mx-auto px-6 py-3 flex items-center justify-between">
                <Link href="/" className="flex items-center gap-2">
                  <div className="w-2 h-2 rounded-full bg-green-500" />
                  <span className="font-bold tracking-tight">ParqueRiego</span>
                  <span className="text-xs text-muted-foreground hidden sm:inline">Cono Sur · Edge AI</span>
                </Link>
                <div className="flex items-center gap-1 text-sm">
                  <NavLink href="/">Dashboard</NavLink>
                  <NavLink href="/debug">Debug</NavLink>
                  <ThemeToggle />
                </div>
              </div>
            </nav>
            <main className="max-w-7xl mx-auto px-6 py-6">{children}</main>
          </ConvexClientProvider>
        </ThemeProvider>
      </body>
    </html>
  );
}

function NavLink({ href, children }: { href: string; children: React.ReactNode }) {
  return (
    <Link
      href={href}
      className="px-3 py-1.5 rounded-md hover:bg-secondary text-muted-foreground hover:text-foreground transition-colors"
    >
      {children}
    </Link>
  );
}
