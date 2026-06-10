// ContentView.swift
import SwiftUI

struct ContentView: View {
    @AppStorage("InputMethod") var inputMethod: Int = 1
    @AppStorage("InputType") var inputType: Int = 0
    @AppStorage("CodeTable") var codeTable: Int = 0
    
    var body: some View {
        VStack(alignment: .leading, spacing: 20) {
            Text("OpenKey Settings")
                .font(.title)
                .padding(.top)
            Picker("Input Method", selection: $inputMethod) {
                Text("Vietnamese").tag(1)
                Text("English").tag(0)
            }
            .pickerStyle(SegmentedPickerStyle())
            
            Picker("Input Type", selection: $inputType) {
                Text("Telex").tag(0)
                Text("VNI").tag(1)
                Text("Simple Telex 1").tag(2)
                Text("Simple Telex 2").tag(3)
            }
            .pickerStyle(SegmentedPickerStyle())
            
            Picker("Code Table", selection: $codeTable) {
                Text("Unicode").tag(0)
                Text("TCVN3").tag(1)
                Text("VNI Windows").tag(2)
                Text("Unicode Composite").tag(3)
                Text("CP1258").tag(4)
            }
            .pickerStyle(SegmentedPickerStyle())
            Spacer()
        }
        .padding()
    }
}

struct ContentView_Previews: PreviewProvider {
    static var previews: some View {
        ContentView()
    }
}

