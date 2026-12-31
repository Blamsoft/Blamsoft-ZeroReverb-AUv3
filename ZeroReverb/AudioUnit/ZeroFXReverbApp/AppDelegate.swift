/*
	Copyright (C) 2015 Apple Inc. All Rights Reserved.
	See LICENSE.txt for this sample’s licensing information
	
	Abstract:
	Main entry point to the application.
*/

import UIKit

@UIApplicationMain
class AppDelegate: UIResponder, UIApplicationDelegate {
    // MARK: Properties
    
	var window: UIWindow?

	func application(_ application: UIApplication, configurationForConnecting connectingSceneSession: UISceneSession, options: UIScene.ConnectionOptions) -> UISceneConfiguration {
		let configuration = UISceneConfiguration(name: "Default Configuration", sessionRole: connectingSceneSession.role)
		configuration.delegateClass = SceneDelegate.self
		configuration.storyboard = UIStoryboard(name: "Main", bundle: nil)
		return configuration
	}
}

class SceneDelegate: UIResponder, UIWindowSceneDelegate {
	var window: UIWindow?

	func scene(_ scene: UIScene, willConnectTo session: UISceneSession, options connectionOptions: UIScene.ConnectionOptions) {
		guard let windowScene = scene as? UIWindowScene else { return }

		let window = self.window ?? UIWindow(windowScene: windowScene)
		if window.rootViewController == nil {
			window.rootViewController = UIStoryboard(name: "Main", bundle: nil).instantiateInitialViewController()
		}
		self.window = window
		window.makeKeyAndVisible()

		(UIApplication.shared.delegate as? AppDelegate)?.window = window
	}
}
