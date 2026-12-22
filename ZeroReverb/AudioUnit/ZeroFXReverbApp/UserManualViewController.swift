//
//  UserManualViewController.swift
//  ZeroFXReverb
//
//  Created by Andrew John Best on 10/21/15.
//
//

import UIKit
import WebKit

class UserManualViewController: UIViewController {
    private let webView = WKWebView(frame: .zero)

    override func viewDidLoad() {
        super.viewDidLoad()

        let banner = UILabel()
        banner.translatesAutoresizingMaskIntoConstraints = false
        banner.numberOfLines = 0
        banner.textAlignment = .center
        banner.font = UIFont.systemFont(ofSize: 13)
        banner.textColor = UIColor.darkGray
        banner.backgroundColor = UIColor(white: 0.95, alpha: 1)
        banner.text = "Load Zero Reverb as an AUv3 plug-in inside a host such as GarageBand, AUM, or Logic Pro. This app installs the plug-in."
        view.addSubview(banner)

        webView.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(webView)
        let guide = view.safeAreaLayoutGuide
        NSLayoutConstraint.activate([
            banner.topAnchor.constraint(equalTo: guide.topAnchor),
            banner.leadingAnchor.constraint(equalTo: guide.leadingAnchor),
            banner.trailingAnchor.constraint(equalTo: guide.trailingAnchor),
            webView.topAnchor.constraint(equalTo: banner.bottomAnchor),
            webView.leadingAnchor.constraint(equalTo: guide.leadingAnchor),
            webView.trailingAnchor.constraint(equalTo: guide.trailingAnchor),
            webView.bottomAnchor.constraint(equalTo: guide.bottomAnchor),
        ])

        guard let path = Bundle.main.path(forResource: "ZeroReverbUserManual", ofType: "pdf") else {
            showMissingManual()
            return
        }
        let url = URL(fileURLWithPath: path)
        webView.loadFileURL(url, allowingReadAccessTo: url.deletingLastPathComponent())
    }

    private func showMissingManual() {
        webView.isHidden = true
        let label = UILabel()
        label.text = "The user manual is not included in this build."
        label.textAlignment = .center
        label.numberOfLines = 0
        label.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(label)
        let guide = view.safeAreaLayoutGuide
        NSLayoutConstraint.activate([
            label.leadingAnchor.constraint(equalTo: guide.leadingAnchor, constant: 24),
            label.trailingAnchor.constraint(equalTo: guide.trailingAnchor, constant: -24),
            label.centerYAnchor.constraint(equalTo: guide.centerYAnchor),
        ])
    }
}
