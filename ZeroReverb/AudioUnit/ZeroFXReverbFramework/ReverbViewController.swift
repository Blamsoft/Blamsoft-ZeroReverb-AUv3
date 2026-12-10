/*
	Copyright (C) 2015 Apple Inc. All Rights Reserved.
	See LICENSE.txt for this sample’s licensing information
	
	Abstract:
	View controller for the FilterDemo audio unit. This is the app extension's principal class, responsible for creating both the audio unit and its view.
*/

import UIKit
import CoreAudioKit

open class FilterDemoViewController: AUViewController, AUAudioUnitFactory {
    // MARK: Properties
    
    @IBOutlet weak var midTimeSlider: LinearSlider!
    @IBOutlet weak var lowTimeSlider: LinearSlider!
    @IBOutlet weak var crossoverSlider: BWCircularSlider!
    @IBOutlet weak var dampingSlider: BWCircularSlider!
    @IBOutlet weak var delaySlider: BWCircularSlider!
    @IBOutlet weak var mixSlider: BWCircularSlider!

    // Mid Time Slider
    @IBAction func midTimeSliderChanged(_ sender: LinearSlider) {
        timeMidParameter?.setValue(Float(1*pow(10, 0 + 1.623249290397901*sender.knobValue)), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.1f", timeMidParameter!.value)
    }
    
    @IBAction func midTimeSliderDidBegin(_ sender: LinearSlider) {
        timeMidParameter?.setValue(timeMidParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func midTimeSliderDidEnd(_ sender: LinearSlider) {
        timeMidParameter?.setValue(Float(1*pow(10, 0 + 1.623249290397901*sender.knobValue)), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.1f", timeMidParameter!.value)
    }
    
    // Low Time Slider
    @IBAction func lowTimeSliderChanged(_ sender: LinearSlider) {
        timeLowParameter?.setValue(Float(1*pow(10, 0 + 1.623249290397901*sender.knobValue)), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.1f", timeLowParameter!.value)
    }
    
    @IBAction func lowTimeSliderDidBegin(_ sender: LinearSlider) {
        timeLowParameter?.setValue(timeLowParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func lowTimeSliderDidEnd(_ sender: LinearSlider) {
        timeLowParameter?.setValue(Float(1*pow(10, 0 + 1.623249290397901*sender.knobValue)), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.1f", timeLowParameter!.value)
    }
    
    // Crossover Slider
    @IBAction func crossoverSliderChanged(_ sender: BWCircularSlider) {
        crossoverParameter?.setValue(Float(50*pow(10, 0 + 1.301029995663981*sender.knobValue)), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.0f", crossoverParameter!.value)
    }
    
    @IBAction func crossoverSliderDidBegin(_ sender: BWCircularSlider) {
        crossoverParameter?.setValue(crossoverParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func crossoverSliderDidEnd(_ sender: BWCircularSlider) {
        crossoverParameter?.setValue(Float(50*pow(10, 0 + 1.301029995663981*sender.knobValue)), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.0f", crossoverParameter!.value)
    }
    
    // Damping Slider
    @IBAction func dampingSliderChanged(_ sender: BWCircularSlider) {
        dampingParameter?.setValue(1000*Float(1.5*pow(10, 0 + 1.166331421766525*sender.knobValue)), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.1f", dampingParameter!.value/1000)
    }
    
    @IBAction func dampingSliderDidBegin(_ sender: BWCircularSlider) {
        dampingParameter?.setValue(dampingParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func dampingSliderDidEnd(_ sender: BWCircularSlider) {
        dampingParameter?.setValue(1000*Float(1.5*pow(10, 0 + 1.166331421766525*sender.knobValue)), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.1f", dampingParameter!.value/1000)
    }
    
    // Delay Slider
    @IBAction func delaySliderChanged(_ sender: BWCircularSlider) {
        delayParameter?.setValue(Float(250*sender.knobValue), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.1f", delayParameter!.value)
    }
    
    @IBAction func delaySliderDidBegin(_ sender: BWCircularSlider) {
        delayParameter?.setValue(delayParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func delaySliderDidEnd(_ sender: BWCircularSlider) {
        delayParameter?.setValue(Float(250*sender.knobValue), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.1f", delayParameter!.value)
    }
    
    // Mix Slider
    @IBAction func mixSliderChanged(_ sender: BWCircularSlider) {
        mixParameter?.setValue(Float(100*sender.knobValue), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.0f", mixParameter!.value)
    }
    
    @IBAction func mixSliderDidBegin(_ sender: BWCircularSlider) {
        mixParameter?.setValue(mixParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func mixSliderDidEnd(_ sender: BWCircularSlider) {
        mixParameter?.setValue(Float(100*sender.knobValue), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.0f", mixParameter!.value)
    }

    /*
		When this view controller is instantiated within the FilterDemoApp, its
        audio unit is created independently, and passed to the view controller here.
	*/
    open var audioUnit: AUv3FilterDemo? {
        didSet {
			/*
				We may be on a dispatch worker queue processing an XPC request at 
                this time, and quite possibly the main queue is busy creating the 
                view. To be thread-safe, dispatch onto the main queue.
				
				It's also possible that we are already on the main queue, so to
                protect against deadlock in that case, dispatch asynchronously.
			*/
			DispatchQueue.main.async {
				if self.isViewLoaded {
					self.connectViewWithAU()
				}
			}
        }
    }
	
    var timeMidParameter: AUParameter?
    var timeLowParameter: AUParameter?
    var crossoverParameter: AUParameter?
    var dampingParameter: AUParameter?
    var delayParameter: AUParameter?
    var mixParameter: AUParameter?
	var parameterObserverToken: AUParameterObserverToken?
    
	/*
		This implements the required `NSExtensionRequestHandling` protocol method.
		Note that this may become unnecessary in the future, if `AUViewController`
        implements the override.
	*/
	open override func beginRequest(with context: NSExtensionContext) { }
	
	/*
		This implements the required `AUAudioUnitFactory` protocol method.
		When this view controller is instantiated in an extension process, it 
        creates its audio unit.
	*/
	open func createAudioUnit(with componentDescription: AudioComponentDescription) throws -> AUAudioUnit {
        audioUnit = try AUv3FilterDemo(componentDescription: componentDescription, options: [])

        return audioUnit!
	}

	open override func viewDidLoad() {
		super.viewDidLoad()
		
        guard audioUnit != nil else { return }

        connectViewWithAU()
	}
	
	/*
		We can't assume anything about whether the view or the AU is created first.
		This gets called when either is being created and the other has already 
        been created.
	*/
    func parameterObserver (_ address: AUParameterAddress, value: AUValue) -> Void {
        DispatchQueue.main.async {
            if address == self.timeMidParameter!.address {
                //self.timeMidLabel.text = self.timeMidParameter!.stringFromValue(nil)
                self.midTimeSlider.displayText = String(format: "%.1f", self.timeMidParameter!.value)
                self.midTimeSlider.knobValue = log10(self.timeMidParameter!.value)/1.623249290397901
                self.midTimeSlider.setNeedsDisplay()
            }
            else if address == self.timeLowParameter!.address {
                //self.timeLowLabel.text = self.timeLowParameter!.stringFromValue(nil)
                self.lowTimeSlider.displayText = String(format: "%.1f", self.timeLowParameter!.value)
                self.lowTimeSlider.knobValue = log10(self.timeLowParameter!.value)/1.623249290397901
                self.lowTimeSlider.setNeedsDisplay()
            }
            else if address == self.crossoverParameter!.address {
                //self.crossoverLabel.text = self.crossoverParameter!.stringFromValue(nil)
                self.crossoverSlider.displayText = String(format: "%.0f", self.crossoverParameter!.value)
                self.crossoverSlider.knobValue = (log10(self.crossoverParameter!.value/50) + 0)/1.301029995663981
                self.crossoverSlider.setNeedsDisplay()
            }
            else if address == self.dampingParameter!.address {
                //self.dampingLabel.text = self.dampingParameter!.stringFromValue(nil)
                self.dampingSlider.displayText = String(format: "%.1f", self.dampingParameter!.value/1000)
                self.dampingSlider.knobValue = (log10(self.dampingParameter!.value/1000/1.5) + 0)/1.166331421766525
                self.dampingSlider.setNeedsDisplay()
            }
            else if address == self.delayParameter!.address {
                //self.delayLabel.text = self.delayParameter!.stringFromValue(nil)
                self.delaySlider.displayText = String(format: "%.1f", self.delayParameter!.value)
                self.delaySlider.knobValue = self.delayParameter!.value/250
                self.delaySlider.setNeedsDisplay()
            }
            else if address == self.mixParameter!.address {
                //self.mixLabel.text = self.mixParameter!.stringFromValue(nil)
                self.mixSlider.displayText = String(format: "%.0f", self.mixParameter!.value)
                self.mixSlider.knobValue = self.mixParameter!.value/100
                self.mixSlider.setNeedsDisplay()
            }
        }
    }
    
	func connectViewWithAU() {
		guard let paramTree = audioUnit?.parameterTree else { return }

        timeMidParameter = paramTree.value(forKey: "timemid") as? AUParameter
        timeLowParameter = paramTree.value(forKey: "timelow") as? AUParameter
        crossoverParameter = paramTree.value(forKey: "crossover") as? AUParameter
        dampingParameter = paramTree.value(forKey: "damping") as? AUParameter
        delayParameter = paramTree.value(forKey: "delay") as? AUParameter
        mixParameter = paramTree.value(forKey: "mix") as? AUParameter
		
		parameterObserverToken = paramTree.token(byAddingParameterObserver: parameterObserver)
        
        parameterObserver(timeMidParameter!.address, value: timeMidParameter!.value)
        parameterObserver(timeLowParameter!.address, value: timeLowParameter!.value)
        parameterObserver(crossoverParameter!.address, value: crossoverParameter!.value)
        parameterObserver(dampingParameter!.address, value: dampingParameter!.value)
        parameterObserver(delayParameter!.address, value: delayParameter!.value)
        parameterObserver(mixParameter!.address, value: mixParameter!.value)
	}
}
