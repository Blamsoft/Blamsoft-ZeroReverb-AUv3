//
//  UserManualViewController.swift
//  ZeroFXReverb
//
//  Created by Andrew John Best on 10/21/15.
//
//

import UIKit
import WebKit

class UserManualViewController: UIViewController, UIWebViewDelegate {
    @IBOutlet weak var webView: WKWebView!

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
        for constraint in view.constraints {
            let pinsWebViewTop = (constraint.firstItem as? UIView) == webView && constraint.firstAttribute == .top
            let pinsTopToWebView = (constraint.secondItem as? UIView) == webView && constraint.secondAttribute == .top
            if pinsWebViewTop || pinsTopToWebView {
                constraint.isActive = false
            }
        }
        NSLayoutConstraint.activate([
            banner.topAnchor.constraint(equalTo: view.safeAreaLayoutGuide.topAnchor),
            banner.leadingAnchor.constraint(equalTo: view.leadingAnchor),
            banner.trailingAnchor.constraint(equalTo: view.trailingAnchor),
            webView.topAnchor.constraint(equalTo: banner.bottomAnchor),
        ])
        let url = URL(fileURLWithPath: Bundle.main.path(forResource: "ZeroReverbUserManual", ofType: "pdf")!)
        let request = URLRequest(url: url)
        webView.load(request)
    }
}
