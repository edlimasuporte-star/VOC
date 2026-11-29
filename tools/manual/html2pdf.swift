// Converte um HTML com paginas fixas (<section class="page">, 595 x 842 px = A4) em PDF,
// usando o WebKit do macOS (sem dependencias externas).
// Uso: swift html2pdf.swift <entrada.html> <saida.pdf> <pasta com permissao de leitura>
import AppKit
import PDFKit
import WebKit

let args = CommandLine.arguments
guard args.count >= 4 else { print("usage: html2pdf in.html out.pdf readDir"); exit(1) }
let input = URL(fileURLWithPath: args[1]), output = URL(fileURLWithPath: args[2])
let readDir = URL(fileURLWithPath: args[3], isDirectory: true)

final class Renderer: NSObject, WKNavigationDelegate {
    let web = WKWebView(frame: NSRect(x: 0, y: 0, width: 595, height: 842))
    let doc = PDFDocument()
    var rects: [CGRect] = []

    func start() {
        web.navigationDelegate = self
        web.loadFileURL(input, allowingReadAccessTo: readDir)
    }

    func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) {
        // espera as fontes e imagens
        let js = "document.fonts.ready.then(() => Array.from(document.querySelectorAll('section.page')).map(p => { const r = p.getBoundingClientRect(); return [r.left + window.scrollX, r.top + window.scrollY, r.width, r.height]; }))"
        webView.callAsyncJavaScript("return await " + js, arguments: [:], in: nil, in: .page) { result in
            switch result {
            case .success(let value):
                let list = value as? [[Double]] ?? []
                self.rects = list.map { CGRect(x: $0[0], y: $0[1], width: $0[2], height: $0[3]) }
                let total = self.rects.last.map { $0.maxY } ?? 842
                self.web.setFrameSize(NSSize(width: 595, height: total))
                DispatchQueue.main.asyncAfter(deadline: .now() + 0.6) { self.renderPage(0) }
            case .failure(let e):
                print("JS error: \(e)"); exit(2)
            }
        }
    }

    func renderPage(_ i: Int) {
        guard i < rects.count else {
            doc.write(to: output)
            print("wrote \(output.path) (\(rects.count) pages)")
            exit(0)
        }
        let cfg = WKPDFConfiguration()
        cfg.rect = rects[i]
        web.createPDF(configuration: cfg) { result in
            if case .success(let data) = result, let page = PDFDocument(data: data)?.page(at: 0) {
                self.doc.insert(page, at: self.doc.pageCount)
            } else { print("page \(i) failed") }
            self.renderPage(i + 1)
        }
    }
}

let app = NSApplication.shared
app.setActivationPolicy(.prohibited)
let renderer = Renderer()
renderer.start()
app.run()
